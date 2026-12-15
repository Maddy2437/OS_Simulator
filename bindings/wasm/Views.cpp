#include "Views.hpp"
#include <span>

namespace kernelx::web {
namespace {
constexpr const char* ops[]{"Read", "Write", "Execute"};
constexpr const char* cache[]{"Bypass", "Hit", "Miss"};
constexpr const char* resolution[]{"None", "Loaded", "Replaced", "Exhausted", "No eligible victim"};
constexpr const char* kinds[]{"Initial", "Automatic", "Manual", "Branch"};
constexpr const char* causes[]{"Admit", "Dispatch", "Preempt", "Request I/O", "I/O done",
                               "Wait", "Child exit", "Exit", "Kill", "Reject"};

JS owner(FrameOwner o) { return object({{"pid", js(o.pid)}, {"vpn", js(o.vpn)}}); }
JS rights(Permissions p) {
    return js(std::string{p.read ? 'R' : '-', p.write ? 'W' : '-', p.execute ? 'X' : '-'});
}
JS page(VirtualPage vpn, const PageTableEntry& p) {
    return object({{"vpn", js(vpn)}, {"frame", js(p.frame)}, {"present", js(p.present())},
                   {"permissions", rights(p.permissions)}, {"dirty", js(p.dirty)}, {"accessed", js(p.referenced)}});
}
JS line(const TlbEntry& t) {
    auto out = owner(t.page);
    out.set("frame", js(t.frame));
    out.set("permissions", rights(t.permissions));
    out.set("lastUse", js(t.last_use));
    out.set("valid", t.valid);
    return out;
}
JS victim(const ReplacementInfo& v) {
    return object({{"victim", owner(v.victim.page)}, {"incoming", owner(v.incoming)},
                   {"frame", js(v.victim.frame)}, {"dirty", js(v.dirty)}, {"policy", js(to_string(v.algorithm))}});
}
JS translation(const TranslationResult& r) {
    return object({{"pid", js(r.pid)}, {"address", js(r.address)}, {"vpn", js(r.vpn)}, {"offset", js(r.offset)},
                   {"access", js(ops[static_cast<unsigned>(r.access)])}, {"at", js(r.at)},
                   {"status", js(to_string(r.status))}, {"frame", js(r.frame)}, {"physical", js(r.physical)},
                   {"resolution", js(resolution[static_cast<unsigned>(r.resolution)])}});
}
JS detail(const MemoryDetail& data) {
    return std::visit([](const auto& m) -> JS {
        using T = std::decay_t<decltype(m)>;
        if constexpr (std::is_same_v<T, PageChange>) return page(m.vpn, m.entry);
        if constexpr (std::is_same_v<T, ReplacementInfo>) return victim(m);
        if constexpr (std::is_same_v<T, TranslationResult>) return translation(m);
        if constexpr (std::is_same_v<T, TlbEntry>) return line(m);
        if constexpr (std::is_same_v<T, SpaceChange>) return object({{"bytes", js(m.bytes)}});
        if constexpr (std::is_same_v<T, AccessRequest>)
            return object({{"address", js(m.address)}, {"access", js(ops[static_cast<unsigned>(m.type)])}});
        if constexpr (std::is_same_v<T, PageReference>)
            return object({{"address", js(m.address)}, {"access", js(ops[static_cast<unsigned>(m.access)])},
                           {"reference", js(m.sequence)}});
    }, data);
}
JS memory(const MemoryManager& vm) {
    const auto m = vm.snapshot();
    const auto& p = m.performance;
    const auto& t = p.tlb;
    return object({
        {"policy", js(to_string(m.config.replacement))}, {"pageSize", js(m.config.page_size)},
        {"total", js(m.physical.total)}, {"occupied", js(p.occupied_frames)}, {"free", js(p.free_frames)},
        {"utilization", js(m.physical.utilization)}, {"faults", js(p.page_faults)}, {"allFaults", js(m.statistics.faults)},
        {"evictions", js(p.evictions)}, {"writes", js(p.write_backs)}, {"faultRate", js(p.fault_rate())},
        {"capacity", js(m.config.tlb_capacity)}, {"hits", js(t.hits)}, {"misses", js(t.misses)},
        {"hitRatio", js(t.hit_ratio())}, {"invalidations", js(t.invalidations)}, {"tlbEvictions", js(t.evictions)},
        {"tlb", list(m.translations, line)}, {"references", list(vm.references(), reference)},
        {"spaces", list(m.spaces, [](const auto& s) {
            return object({{"pid", js(s.pid)}, {"limit", js(s.limit)}, {"mapped", js(s.mapped)},
                {"pages", list(s.entries, [](const auto& e) { return page(e.first, e.second); })}});
        })},
        {"frames", list(m.physical.owners, [&](const auto& pair) {
            const auto& o = pair.second;
            auto out = page(o.vpn, vm.space(o.pid).table().at(o.vpn));
            out.set("pid", js(o.pid));
            return out;
        })}
    });
}

std::string_view tag(const Payload& payload) {
    return std::visit([](const auto& e) -> std::string_view {
        using T = std::decay_t<decltype(e)>;
        if constexpr (requires { e.kind; }) return to_string(e.kind);
        if constexpr (std::is_same_v<T, ProcessArrival>) return "ProcessArrival";
        if constexpr (std::is_same_v<T, TimerInterrupt>) return "TimerInterrupt";
        if constexpr (std::is_same_v<T, IoRequest>) return "IoRequest";
        if constexpr (std::is_same_v<T, IoCompleted>) return "IoCompleted";
        if constexpr (std::is_same_v<T, ContextSwitchCompleted>) return "ContextSwitchCompleted";
        if constexpr (std::is_same_v<T, CpuDispatch>) return "CpuDispatch";
        if constexpr (std::is_same_v<T, CpuSliceEnded>) return "CpuSliceEnded";
        if constexpr (std::is_same_v<T, SchedulingPoint>) return "SchedulingPoint";
        if constexpr (std::is_same_v<T, QuantumExpired>) return "QuantumExpired";
    }, payload);
}
JS transition(ProcessId pid, const Transition& t) {
    return object({{"pid", js(pid)}, {"at", js(t.at)}, {"from", js(to_string(t.from))},
                   {"to", js(to_string(t.to))}, {"cause", js(causes[static_cast<unsigned>(t.cause)])}});
}
JS event(const HistoryEntry& row) {
    const auto& payload = row.event.payload();
    const auto* notice = std::get_if<ProcessEvent>(&payload);
    return object({
        {"position", js(row.position)}, {"sequence", js(row.event.sequence())}, {"time", js(row.event.timestamp())},
        {"type", js(tag(payload))}, {"pid", js(row.subject)}, {"origin", js(row.origin)},
        {"outcome", js(to_string(row.outcome))}, {"related", notice ? js(notice->related()) : JS::null()},
        {"space", notice && notice->space_change ? js(to_string(*notice->space_change)) : JS::null()},
        {"data", row.memory ? detail(*row.memory) : JS::null()},
        {"transitions", list(row.transitions, [](const auto& t) { return transition(t.pid, t.change); })},
        {"decisions", list(row.decisions, [](const auto& d) {
            return object({{"pid", js(d.pid)}, {"other", js(d.other)}, {"reason", js(explain(d))}});
        })},
        {"slices", list(row.closed_slices, [](const auto& s) {
            return object({{"pid", js(s.pid)}, {"start", js(s.start)}, {"end", js(s.end)}});
        })}
    });
}
JS process(const ProcessControlBlock& p, const ProcessMetrics& m) {
    return object({
        {"pid", js(p.pid)}, {"name", js(p.program.name)}, {"state", js(to_string(p.state))}, {"pc", js(p.pc)},
        {"parent", js(p.parent)}, {"arrival", js(p.arrival)}, {"priority", js(p.program.priority)},
        {"remaining", js(p.remaining)}, {"burst", js(p.program.burst)}, {"cpu", js(m.cpu)},
        {"ioDue", js(p.io_due)}, {"blocked", js(m.blocked)}, {"waiting", js(m.waiting)},
        {"completion", js(m.completion)}, {"turnaround", js(m.turnaround)}, {"response", js(m.response)},
        {"transitions", list(p.transitions, [&](const auto& t) { return transition(p.pid, t); })}
    });
}
JS queue(const std::deque<ProcessId>& ids) { return list(ids, [](auto pid) { return js(pid); }); }
} // namespace

JS reference(const ReferenceRecord& r) {
    auto out = translation(r.result);
    out.set("initial", js(to_string(r.initial)));
    out.set("tlb", js(cache[static_cast<unsigned>(r.tlb)]));
    out.set("replacement", r.replacement ? victim(*r.replacement) : JS::null());
    return out;
}
JS metrics(const SchedulingMetrics& m) {
    return object({{"elapsed", js(m.elapsed)}, {"cpu", js(m.cpu)}, {"idle", js(m.idle)},
        {"switching", js(m.switching)}, {"switches", js(m.switches)}, {"completed", js(m.completed)},
        {"waiting", js(m.average_waiting)}, {"response", js(m.average_response)}, {"turnaround", js(m.average_turnaround)},
        {"utilization", js(m.utilization)}, {"throughput", js(m.throughput)}});
}
JS view(const DebuggerController& d, std::size_t offset) {
    const auto& os = d.simulation();
    const auto chart = gantt_chart(os);
    const auto m = measure(os, chart);
    const auto history = std::span{d.history().entries()};
    return object({
        {"time", js(os.kernel().now())}, {"status", js(to_string(os.kernel().status()))},
        {"pending", js(os.kernel().pending())}, {"position", js(d.position())}, {"branch", js(d.active_branch())},
        {"running", js(os.cpu().running())}, {"target", js(os.cpu().target())}, {"ready", queue(os.ready().entries())},
        {"metrics", metrics(m)}, {"memory", memory(os.memory())},
        {"processes", list(m.processes, [&](const auto& row) { return process(os.get(row.pid), row); })},
        {"segments", list(chart.segments, [](const auto& s) {
            return object({{"start", js(s.start)}, {"end", js(s.end)}, {"pid", js(s.pid)},
                           {"from", js(s.from)}, {"reserved", js(s.reserved)},
                           {"kind", js(s.pid ? "CPU" : s.type == SegmentType::Idle ? "Idle" : "Switch")}});
        })},
        {"branches", list(d.branches(), [](const auto& b) {
            return object({{"id", js(b.id)}, {"name", js(b.name)}, {"fork", js(b.fork)}, {"parent", js(b.parent)}});
        })},
        {"checkpoints", list(d.snapshots().list(), [](const auto& c) {
            return object({{"id", js(c.id)}, {"position", js(c.position)}, {"time", js(c.time)},
                           {"branch", js(c.branch)}, {"kind", js(kinds[static_cast<unsigned>(c.kind)])}});
        })},
        {"offset", js(offset)}, {"events", list(history.subspan(offset), event)}
    });
}

// Diff groups are native changes. Include both sides even for removed items and reverse comparisons.
JS diff(const DebuggerController& d, SnapshotId a, SnapshotId b) {
    const auto delta = d.compare(a, b);
    auto rows = JS::array();
    unsigned i = 0;
    auto add = [&](std::string label, JS before, JS after) {
        rows.set(i++, object({{"label", js(label)}, {"before", before}, {"after", after}}));
    };
    auto blocked = [&](SnapshotId id) {
        auto out = JS::array();
        unsigned index = 0;
        for (const auto& [pid, pcb] : d.snapshots().get(id).state.processes)
            if (pcb.state == ProcessState::Blocked) out.set(index++, js(pid));
        return out;
    };
    add("Virtual time", js(delta.kernel.before.now), js(delta.kernel.after.now));
    add("Executed events", js(d.snapshots().get(a).metadata.position), js(d.snapshots().get(b).metadata.position));
    add("Pending events", js(delta.kernel.before.pending), js(delta.kernel.after.pending));
    add("CPU owner", js(delta.running.before), js(delta.running.after));
    add("Ready", queue(delta.ready.before), queue(delta.ready.after));
    add("Blocked", blocked(a), blocked(b));
    add("Context switches", js(delta.switches.before), js(delta.switches.after));
    add("CPU segments", js(delta.segments.common + delta.segments.removed.size()),
                        js(delta.segments.common + delta.segments.added.size()));
    add("Page faults", js(delta.performance.before.page_faults), js(delta.performance.after.page_faults));
    add("TLB hits", js(delta.performance.before.tlb.hits), js(delta.performance.after.tlb.hits));
    add("TLB misses", js(delta.performance.before.tlb.misses), js(delta.performance.after.tlb.misses));
    auto change = [&](std::string label, const auto& edit, auto format) {
        add(label, edit.before ? format(*edit.before) : JS::null(), edit.after ? format(*edit.after) : JS::null());
    };
    for (const auto& [pid, e] : delta.processes)
        change("P" + std::to_string(number(pid)), e, [](const auto& p) {
            return object({{"state", js(to_string(p.state))}, {"remaining", js(p.remaining)}, {"pc", js(p.pc)}});
        });
    for (const auto& [id, e] : delta.frames)
        change("Frame " + std::to_string(static_cast<unsigned>(id)), e, owner);
    auto key = [](FrameOwner p) {
        return "P" + std::to_string(number(p.pid)) + " · VPN " + std::to_string(static_cast<unsigned>(p.vpn));
    };
    for (const auto& [p, e] : delta.pages)
        change(key(p), e, [&](const auto& entry) { return page(p.vpn, entry); });
    for (const auto& [p, e] : delta.translations) change("TLB " + key(p), e, line);
    return object({{"identical", js(delta.identical)}, {"rows", rows}});
}
} // namespace kernelx::web
