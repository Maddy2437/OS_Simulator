#include "debugger/SimulationSnapshot.hpp"
#include <set>
#include <stdexcept>
#include <unordered_set>

namespace kernelx {
namespace {
void require(bool condition, const char* reason) {
    if (!condition) throw std::invalid_argument(reason);
}

void check_kernel(const SimulationSnapshot& s) {
    const auto& k = s.kernel;
    const auto [status, now, pending, count] = k.state;
    using enum SimulationStatus;
    require(status == Created || status == Ready || status == Paused || status == Completed, "invalid lifecycle");
    require((status != Completed || !pending) && (status != Paused || pending) &&
            (status != Created || (!pending && !count && !k.last_issued)), "inconsistent lifecycle");
    require(pending == k.heap.size() && count == k.events.size() && count == k.outcomes.size(), "kernel size");
    std::unordered_set<Sequence> issued;
    issued.reserve(count + pending);
    auto check = [&](const SimulationEvent& event) {
        require(event.sequence() <= k.last_issued && issued.insert(event.sequence()).second, "event sequence");
        if (const auto* e = std::get_if<MemoryEvent>(&event.payload())) {
            require(e->detail < s.memory.details.size(), "missing memory detail");
            const auto& detail = s.memory.details.at(e->detail);
            require((e->kind == MemoryKind::AccessRequested) == std::holds_alternative<AccessRequest>(detail),
                    "invalid access command");
        }
    };
    Tick time = 0;
    Sequence last = 0;
    for (std::size_t i = 0; i < count; ++i) {
        const auto& event = k.events.at(i);
        check(event);
        require(event.timestamp() > time || (event.timestamp() == time && event.sequence() > last), "event order");
        require(k.outcomes.at(i) == EventOutcome::Handled, "unfinished kernel event");
        time = event.timestamp();
        last = event.sequence();
    }
    require(time == now, "clock does not match event position");
    std::size_t decisions = 0;
    for (const auto& event : k.heap) {
        check(event);
        require(event.timestamp() > now || (event.timestamp() == now && event.sequence() > last), "past event");
        if (std::holds_alternative<SchedulingPoint>(event.payload())) ++decisions;
    }
    require(decisions == static_cast<std::size_t>(s.cpu.decision_pending), "scheduling point count");
}

const SimulationEvent& deadline(const KernelImage& k, Sequence seq) {
    const auto it = std::ranges::find(k.heap, seq, &SimulationEvent::sequence);
    if (it == k.heap.end()) throw std::invalid_argument("lost pending deadline");
    return *it;
}

void check_processes(const SimulationSnapshot& s) {
    const auto& cpu = s.cpu;
    const auto now = s.kernel.state.now;
    const std::set<ProcessId> ready(s.ready.begin(), s.ready.end());
    require(ready.size() == s.ready.size(), "duplicate ready PID");
    for (auto pid : ready) require(s.processes.contains(pid), "unknown ready PID");
    if (cpu.algorithm) (void)to_string(*cpu.algorithm);
    require((cpu.algorithm == SchedulingAlgorithm::RoundRobin) == cpu.quantum.has_value() &&
            (!cpu.quantum || *cpu.quantum > 0), "invalid quantum");
    require(cpu.algorithm || (!cpu.decision_pending && !cpu.decisions.size()), "missing scheduler");
    require(!(cpu.running && cpu.target) && (!cpu.target || ready.contains(*cpu.target)) &&
            (!cpu.running || s.processes.contains(*cpu.running)), "CPU owner");
    require(!cpu.expired || (cpu.running && cpu.quantum && cpu.decision_pending), "expired quantum");
    require(!cpu.previous || s.processes.contains(*cpu.previous), "previous owner");
    require(cpu.released_at <= now && cpu.accounted_at <= now && cpu.started_at <= cpu.accounted_at, "CPU time");
    if (cpu.running) {
        require(cpu.accounted_at == now, "unaccounted CPU time");
        if (!cpu.expired) {
            const auto& endpoint = deadline(s.kernel, cpu.pending);
            const auto& payload = endpoint.payload();
            const auto* end = std::get_if<CpuSliceEnded>(&payload);
            const auto* timer = std::get_if<QuantumExpired>(&payload);
            require((end && end->pid == cpu.running) || (timer && timer->pid == cpu.running && cpu.quantum),
                    "incorrect CPU deadline");
            const auto& p = s.processes.at(*cpu.running);
            const auto remaining = p.program.io && !p.planned_io_issued ? p.program.io->after_cpu - p.pc : p.remaining;
            const auto due = endpoint.timestamp() - now;
            if (end) require(due == remaining, "wrong end of burst");
            else require(due < remaining && endpoint.timestamp() - cpu.started_at == *cpu.quantum,
                         "wrong timer deadline");
        } else {
            bool consumed = false;
            for (auto i = s.kernel.events.size(); i > 0; --i) {
                const auto& event = s.kernel.events.at(i - 1);
                if (event.timestamp() != now) break;
                const auto* timer = std::get_if<QuantumExpired>(&event.payload());
                if (event.sequence() == cpu.pending && timer && timer->pid == cpu.running) consumed = true;
            }
            require(consumed && now - cpu.started_at == *cpu.quantum, "lost quantum");
        }
    } else if (cpu.target) {
        const auto& payload = deadline(s.kernel, cpu.pending).payload();
        const auto* done = std::get_if<ContextSwitchCompleted>(&payload);
        const auto* dispatch = std::get_if<CpuDispatch>(&payload);
        require((done && done->pid == cpu.target) || (dispatch && dispatch->pid == cpu.target), "switch deadline");
    } else require(!cpu.pending, "idle CPU deadline");

    std::int64_t next = 1;
    for (const auto& [pid, p] : s.processes) {
        using enum ProcessState;
        require(pid == p.pid && number(pid) == next++, "invalid PID sequence");
        p.program.validate();
        require(!p.parent || (*p.parent < pid && s.processes.contains(*p.parent)), "invalid parent");
        require(p.pc >= 0 && p.pc <= p.program.burst && p.remaining == p.program.burst - p.pc, "CPU progress");
        require((p.state == Ready) == ready.contains(pid) && (p.state == Ready) == p.ready_since.has_value(),
                "ready queue disagrees with PCB");
        require((p.state == Running) == (cpu.running == pid), "running state");
        require((p.state == Terminated) == p.completion.has_value(), "termination state");
        require((p.state == Blocked) == (p.io_due || p.waiting_for) && !(p.io_due && p.waiting_for), "blocked state");
        require((p.state == New || p.io_due) == p.pending_wakeup.has_value(), "wakeup state");
        if (p.pending_wakeup) {
            const auto& e = deadline(s.kernel, *p.pending_wakeup);
            if (p.io_due) {
                const auto* io = std::get_if<IoCompleted>(&e.payload());
                require(io && io->pid == number(pid) && e.timestamp() == p.io_due, "I/O completion");
            } else {
                const auto* arrival = std::get_if<ProcessArrival>(&e.payload());
                require(arrival && arrival->pid == number(pid) && e.timestamp() == p.arrival, "arrival");
            }
        }
        if (p.waiting_for) {
            require(s.processes.contains(*p.waiting_for) && s.processes.at(*p.waiting_for).parent == pid &&
                    s.processes.at(*p.waiting_for).state != Terminated, "child wait");
        }
        auto state = New;
        Tick when = 0;
        for (std::size_t i = 0; i < p.transitions.size(); ++i) {
            const auto& t = p.transitions.at(i);
            require(t.from == state && next_state(t.from, t.cause) == t.to &&
                    t.at >= when && t.at <= now, "transition history");
            when = t.at;
            state = t.to;
        }
        require(p.state == state, "incorrect final process state");
        for (std::size_t i = 0; i < p.event_indices.size(); ++i) {
            require(p.event_indices.at(i) < s.kernel.events.size(), "invalid PCB history index");
        }
    }
    require(s.next_pid == next, "incorrect PID counter");
}

void check_memory(const SimulationSnapshot& s) {
    const auto& m = s.memory;
    const auto& v = m.view;
    const auto& frames = v.physical;
    const auto& config = v.config;
    const auto& stats = v.performance;
    require(frames.total == config.frame_count() && frames.allocated == frames.owners.size() &&
            frames.allocated <= frames.total && frames.free == frames.total - frames.allocated &&
            stats.free_frames == frames.free && stats.occupied_frames == frames.allocated, "frame counts");
    std::map<FrameOwner, Permissions> residents;
    std::set<ProcessId> spaces;
    for (const auto& space : v.spaces) {
        require(spaces.insert(space.pid).second && s.processes.contains(space.pid), "invalid address space");
        require(space.limit == config.limit_for(s.processes.at(space.pid).program.memory_bytes) &&
                space.pages == 1 + (space.limit - 1) / config.page_size, "address space limit");
        std::vector<FrameId> mapped;
        for (const auto& [vpn, pte] : space.entries) {
            require(static_cast<std::uint64_t>(vpn) < space.pages, "invalid VPN");
            if (!pte.frame) {
                require(!pte.dirty && !pte.referenced, "absent page flags");
                continue;
            }
            const FrameOwner owner{space.pid, vpn};
            const auto it = frames.owners.find(*pte.frame);
            require(static_cast<std::uint64_t>(*pte.frame) < frames.total &&
                    it != frames.owners.end() && it->second == owner, "frame ownership");
            mapped.push_back(*pte.frame);
            residents.emplace(owner, pte.permissions);
        }
        require(space.frames == mapped && space.mapped == mapped.size() &&
                space.unmapped == space.pages - space.mapped, "mapped count");
    }
    for (const auto& [pid, p] : s.processes) {
        require(spaces.contains(pid) == (p.state != ProcessState::Terminated), "address space lifetime");
    }
    require(residents.size() == frames.allocated, "orphan frame");
    std::set<FrameOwner> lines;
    require(v.translations.size() <= config.tlb_capacity, "TLB capacity");
    for (const auto& line : v.translations) {
        require(line.valid && line.last_use && line.last_use <= m.tlb_sequence &&
                lines.insert(line.page).second && frames.owners.contains(line.frame) &&
                frames.owners.at(line.frame) == line.page && residents.at(line.page) == line.permissions,
                "stale TLB entry");
    }
    require(frames.utilization == 100.0 * static_cast<double>(frames.allocated) /
            static_cast<double>(frames.total), "frame utilization");
    const auto& r = m.replacement;
    using enum ReplacementAlgorithm;
    const bool ranked = config.replacement != Manual && config.replacement != FreeOnly;
    require(r.ages.size() == (ranked ? residents.size() : 0), "replacement count");
    for (const auto& [page, age] : r.ages) {
        require(residents.contains(page) && age.loaded && age.loaded <= age.touched && age.touched <= r.order,
                "replacement metadata");
    }
    if (r.future) {
        require(config.replacement == Optimal && r.cursor == m.references.size() &&
                r.cursor <= r.future->size(), "Optimal position");
        validate_trace(*r.future);
        for (std::size_t i = 0; i < r.cursor; ++i) {
            require(r.future->at(i) == m.references.at(i).request, "Optimal trace prefix");
        }
    } else require(!r.cursor && (config.replacement != Optimal || !m.references.size()), "missing future trace");
    const auto& a = v.statistics;
    require(a.faults == m.faults.size() && a.reads + a.writes + a.executes == m.references.size() &&
            a.successful + a.faults == m.references.size() + a.resolved, "translation counts");
    MemoryStatistics recorded{};
    MemoryPerformance performance{};
    recorded.exhaustions = a.exhaustions;
    performance.loads = stats.loads;
    performance.tlb.evictions = stats.tlb.evictions;
    performance.tlb.invalidations = stats.tlb.invalidations;
    performance.occupied_frames = frames.allocated;
    performance.free_frames = frames.free;
    for (std::size_t i = 0; i < m.references.size(); ++i) {
        const auto& ref = m.references.at(i);
        const auto& result = ref.result;
        require(ref.request == PageReference{i + 1, result.pid, result.address, result.access} &&
                result.at <= s.kernel.state.now, "reference history");
        if (ref.tlb != TlbOutcome::Bypass) {
            ++performance.tlb.lookups;
            if (ref.tlb == TlbOutcome::Hit) ++performance.tlb.hits;
            else ++performance.tlb.misses;
        }
        if (ref.initial != TranslationStatus::Success) {
            require(recorded.faults < m.faults.size() && m.faults.at(static_cast<std::size_t>(recorded.faults)) ==
                    PageFault{result.pid, result.address, result.vpn, result.access, ref.initial, result.at},
                    "fault history");
        }
        performance.record(ref);
        recorded.record(result);
    }
    require(performance == stats && recorded == a, "performance counts");
}
} // namespace

void StateCodec::validate(const SimulationSnapshot& saved) {
    require(saved.schema == snapshot_schema, "unsupported snapshot schema");
    require(std::ranges::is_heap(saved.kernel.heap, EventQueue::Later{}), "invalid event heap");
    check_kernel(saved);
    check_processes(saved);
    check_memory(saved);
}
} // namespace kernelx
