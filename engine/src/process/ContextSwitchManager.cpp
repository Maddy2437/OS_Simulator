#include "process/ContextSwitchManager.hpp"
#include <limits>
#include <stdexcept>
#include <utility>

namespace kernelx {
Tick checked_deadline(Tick now, Tick delay) {
    if (now < 0 || delay < 0) throw std::invalid_argument("negative time");
    if (delay > std::numeric_limits<Tick>::max() - now) {
        throw std::overflow_error("event deadline exceeds virtual time range");
    }
    return now + delay;
}

ContextSwitchManager::ContextSwitchManager(Tick overhead) : overhead_(overhead) {
    if (overhead < 0) throw std::invalid_argument("negative context switch cost");
}

void ContextSwitchManager::select(SimulationEngine& engine, ProcessId pid) {
    if (target_ || running_) throw std::logic_error("CPU already claimed");
    const auto now = engine.now();
    const auto source = released_at_ == now ? previous_ : std::nullopt;
    const auto cost = source && *source != pid ? overhead_ : 0;
    const auto due = checked_deadline(now, cost);
    engine.schedule(now, ProcessEvent{pid, ProcessKind::ContextSwitchStarted, source});
    pending_ = engine.schedule(due, ContextSwitchCompleted{pid});
    target_ = pid;
}

void ContextSwitchManager::finish_switch(SimulationEngine& engine, ProcessId reserved, ProcessId recipient) {
    if (target_ != reserved) throw std::logic_error("switch target mismatch");
    pending_ = engine.schedule(engine.now(), CpuDispatch{recipient});
    target_ = recipient;
}

void ContextSwitchManager::cancel_switch(SimulationEngine& engine) {
    if (!target_) throw std::logic_error("no target to cancel");
    engine.schedule(engine.now(), ProcessEvent{*target_, ProcessKind::ContextSwitchCancelled});
    if (!engine.cancel(pending_)) throw std::logic_error("missing pending switch");
    target_.reset();
    pending_ = 0;
}

void ContextSwitchManager::start(SimulationEngine& engine, const ProcessControlBlock& pcb) {
    if (target_ != pcb.pid || running_) throw std::logic_error("invalid CPU reservation");
    const auto length = pcb.current_burst();
    if (length <= 0) throw std::logic_error("empty CPU slice");
    // A natural boundary wins ties. Never leave a second timer behind.
    if (quantum_ && *quantum_ < length) {
        pending_ = engine.schedule(checked_deadline(engine.now(), *quantum_), QuantumExpired{pcb.pid});
    } else {
        pending_ = engine.schedule(checked_deadline(engine.now(), length), CpuSliceEnded{pcb.pid});
    }
    started_at_ = accounted_at_ = engine.now();
    pc_start_ = pcb.pc;
    running_ = pcb.pid;
    target_.reset();
}

void ContextSwitchManager::replace_program(SimulationEngine& engine, ProcessControlBlock& pcb,
                                           ProcessConfig program) {
    program.validate();
    const auto first_slice = program.io ? program.io->after_cpu : program.burst;
    (void)checked_deadline(engine.now(), quantum_ && *quantum_ < first_slice ? *quantum_ : first_slice);
    engine.schedule(engine.now(), ProcessEvent{pcb.pid, ProcessKind::ProgramReplaced});
    stop(engine, pcb, false);
    pcb.program = std::move(program);
    pcb.pc = 0;
    pcb.planned_io_issued = false;
    pcb.remaining = pcb.program.burst;
    // The owner stays on the same CPU. No Ready interval or switch charge.
    target_ = pcb.pid;
    start(engine, pcb);
}

void ContextSwitchManager::account(ProcessControlBlock& pcb, Tick now) {
    const auto elapsed = now - accounted_at_;
    if (running_ != pcb.pid || elapsed < 0 || elapsed > pcb.remaining) {
        throw std::logic_error("CPU accounting mismatch");
    }
    pcb.pc += elapsed;
    pcb.cpu_time += elapsed;
    pcb.remaining -= elapsed;
    accounted_at_ = now;
}

void ContextSwitchManager::stop(SimulationEngine& engine, const ProcessControlBlock& pcb,
                                bool at_endpoint) {
    if (running_ != pcb.pid || accounted_at_ != engine.now()) {
        throw std::logic_error("cannot save unrelated CPU context");
    }
    if (!at_endpoint && !engine.cancel(pending_)) throw std::logic_error("missing CPU endpoint");
    slices_.push_back({pcb.pid, started_at_, engine.now(), pc_start_, pcb.pc});
    previous_ = running_;
    released_at_ = engine.now();
    running_.reset();
    pending_ = 0;
}
} // namespace kernelx
