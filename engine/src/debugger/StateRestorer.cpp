#include "debugger/SimulationSnapshot.hpp"
#include <stdexcept>

namespace kernelx {
void StateCodec::restore_memory(MemoryManager& m, const MemoryImage& saved) {
    const auto& view = saved.view;
    // Reconstruct the allocator's lowest-free cursor from the canonical ownership map.
    for (const auto& [frame, owner] : view.physical.owners) {
        (void)m.ram_.frames_.acquire(owner, frame);
    }
    for (const auto& s : view.spaces) {
        m.create_space(s.pid, s.limit);
        auto& table = m.spaces_.at(s.pid).table_;
        table.entries_ = s.entries;
    }
    // Rebind only after all stable PTE nodes exist. Insertion must not charge lookup statistics.
    for (const auto& entry : view.translations) {
        auto& pte = m.spaces_.at(entry.page.pid).table_.entries_.at(entry.page.vpn);
        m.tlb_.lines_.emplace(entry.page, TlbLine{entry, pte});
    }
    m.tlb_.sequence_ = saved.tlb_sequence;
    m.tlb_.stats_ = view.performance.tlb;
    m.replacement_.restore(saved.replacement, view.config.page_size);
    m.stats_ = view.statistics;
    m.performance_ = view.performance;
    m.details_ = saved.details.values();
    m.references_ = saved.references.values();
    m.faults_ = saved.faults.values();
}

std::unique_ptr<ProcessManager> StateCodec::restore(const SimulationSnapshot& saved) {
    validate(saved);
    const auto& c = saved.cpu;
    const auto& config = saved.memory.view.config;
    // Construct in its final location. Built-in handlers capture the new owner by address.
    auto result = c.algorithm
        ? std::make_unique<ProcessManager>(Scheduler{*c.algorithm, c.quantum.value_or(2)}, c.overhead, config)
        : std::make_unique<ProcessManager>(c.overhead, ReadySelector{}, config);
    auto& os = *result;
    const auto& k = saved.kernel;
    auto& engine = os.engine_;
    engine.clock_.advance_to(k.state.now);
    engine.status_ = k.state.status;
    engine.pause_requested_ = k.pause_requested;
    engine.queue_.last_ = k.last_issued;
    engine.queue_.events_ = k.heap;
    // Leave space for the next replay suffix instead of reallocating a long log on its first append.
    constexpr std::size_t headroom = 128;
    engine.log_.events_ = k.events.values(headroom);
    engine.log_.outcomes_ = k.outcomes.values(headroom);

    for (const auto& [pid, p] : saved.processes) {
        auto& row = os.table_.insert(p.program, p.arrival, p.parent);
        if (row.pid != pid) throw std::invalid_argument("noncontiguous PID sequence");
        row.state = p.state;
        row.pc = p.pc;
        row.remaining = p.remaining;
        row.cpu_time = p.cpu_time;
        row.waiting_time = p.waiting_time;
        row.ready_since = p.ready_since;
        row.first_dispatch = p.first_dispatch;
        row.last_dispatch = p.last_dispatch;
        row.completion = p.completion;
        row.io_due = p.io_due;
        row.planned_io_issued = p.planned_io_issued;
        row.pending_wakeup = p.pending_wakeup;
        row.waiting_for = p.waiting_for;
        row.transitions = p.transitions.values();
        row.event_indices = p.event_indices.values();
    }
    os.table_.next_pid_ = saved.next_pid;
    for (auto pid : saved.ready) os.ready_.enqueue(pid);
    os.decision_pending_ = c.decision_pending;
    os.expired_ = c.expired;
    if (os.scheduler_) os.scheduler_->decisions_ = c.decisions.values(headroom);
    auto& cpu = os.cpu_;
    cpu.previous_ = c.previous;
    cpu.target_ = c.target;
    cpu.running_ = c.running;
    cpu.released_at_ = c.released_at;
    cpu.accounted_at_ = c.accounted_at;
    cpu.started_at_ = c.started_at;
    cpu.pc_start_ = c.pc_start;
    cpu.pending_ = c.pending;
    cpu.slices_ = c.slices.values(headroom);
    restore_memory(os.memory_, saved.memory);
    return result;
}
} // namespace kernelx
