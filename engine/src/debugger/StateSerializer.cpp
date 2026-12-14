#include "debugger/SimulationSnapshot.hpp"
#include <stdexcept>

namespace kernelx {
SimulationSnapshot StateCodec::capture(const ProcessManager& os) {
    return encode(os, nullptr);
}

SimulationSnapshot StateCodec::encode(const ProcessManager& os, const SimulationSnapshot* previous) {
    const auto& engine = os.engine_;
    if (engine.status() == SimulationStatus::Running || engine.status() == SimulationStatus::Failed) {
        throw std::logic_error("capture requires a successful event boundary");
    }
    if (os.selector_) throw std::invalid_argument("external selectors cannot be checkpointed");

    SimulationSnapshot out{};
    auto& k = out.kernel;
    k.state = engine.state();
    k.pause_requested = engine.pause_requested_;
    k.last_issued = engine.queue_.last_;
    k.heap = engine.queue_.events_;
    k.events.freeze(engine.history(), previous ? &previous->kernel.events : nullptr);
    k.outcomes.freeze(engine.log_.outcomes_, previous ? &previous->kernel.outcomes : nullptr);
    out.next_pid = os.table_.next_pid_;
    out.ready = os.ready_.entries();
    for (const auto& [pid, p] : os.table_.entries()) {
        const auto* prior = previous && previous->processes.contains(pid) ? &previous->processes.at(pid) : nullptr;
        ProcessImage row{pid, p.parent, p.program, p.state, p.arrival, p.pc, p.remaining, p.cpu_time,
            p.waiting_time, p.ready_since, p.first_dispatch, p.last_dispatch, p.completion, p.io_due,
            p.planned_io_issued, p.pending_wakeup, p.waiting_for, {}, {}};
        row.transitions.freeze(p.transitions, prior ? &prior->transitions : nullptr);
        row.event_indices.freeze(p.event_indices, prior ? &prior->event_indices : nullptr);
        out.processes.emplace(pid, std::move(row));
    }
    const auto& cpu = os.cpu_;
    out.cpu = {cpu.overhead_, cpu.quantum_, cpu.previous_, cpu.target_, cpu.running_, cpu.released_at_,
               cpu.accounted_at_, cpu.started_at_, cpu.pc_start_, cpu.pending_, {}, os.decision_pending_,
               os.expired_, {}, {}};
    out.cpu.slices.freeze(cpu.slices_, previous ? &previous->cpu.slices : nullptr);
    if (os.scheduler_) {
        out.cpu.algorithm = os.scheduler_->algorithm_;
        out.cpu.decisions.freeze(os.scheduler_->decisions_, previous ? &previous->cpu.decisions : nullptr);
    }
    const auto& m = os.memory_;
    out.memory.view = m.snapshot();
    out.memory.tlb_sequence = m.tlb_.sequence_;
    out.memory.replacement = m.replacement_.state();
    out.memory.details.freeze(m.details_, previous ? &previous->memory.details : nullptr);
    out.memory.references.freeze(m.references_, previous ? &previous->memory.references : nullptr);
    out.memory.faults.freeze(m.faults_, previous ? &previous->memory.faults : nullptr);
    return out;
}

// Approximate newly retained value payload, including block handles but excluding allocator overhead.
std::size_t SimulationSnapshot::new_bytes() const {
    std::size_t bytes = sizeof(*this) + kernel.heap.size() * sizeof(SimulationEvent) +
        kernel.events.new_bytes() + kernel.outcomes.new_bytes() + ready.size() * sizeof(ProcessId) +
        cpu.slices.new_bytes() + cpu.decisions.new_bytes() + memory.details.new_bytes() +
        memory.references.new_bytes() + memory.faults.new_bytes();
    for (const auto& [pid, p] : processes) {
        bytes += sizeof(pid) + sizeof(p) + p.program.name.size() + p.transitions.new_bytes() +
                 p.event_indices.new_bytes();
    }
    const auto& v = memory.view;
    bytes += v.translations.size() * sizeof(TlbEntry) +
             v.physical.owners.size() * sizeof(decltype(v.physical.owners)::value_type) +
             memory.replacement.ages.size() * sizeof(decltype(memory.replacement.ages)::value_type);
    if (memory.replacement.future) bytes += memory.replacement.future->size() * sizeof(PageReference);
    for (const auto& s : v.spaces) {
        bytes += sizeof(s) + s.frames.size() * sizeof(FrameId) + s.entries.size() * sizeof(decltype(s.entries)::value_type);
    }
    return bytes;
}
} // namespace kernelx
