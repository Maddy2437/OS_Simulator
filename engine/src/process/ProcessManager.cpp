#include "process/ProcessManager.hpp"
#include <stdexcept>
#include <utility>

namespace kernelx {
ProcessManager::ProcessManager(Tick switch_cost, ReadySelector selector)
    : cpu_(switch_cost), selector_(std::move(selector)) {
    auto& handlers = engine_.dispatcher();
    handlers.register_handler<ProcessEvent>([this](const auto& e) {
        observe(e.pid);
        try_dispatch();
    });
    handlers.register_handler<ProcessArrival>([this](auto e) {
        const ProcessId pid{e.pid};
        observe(pid);
        auto& pcb = table_.edit(pid);
        pcb.pending_wakeup.reset();
        make_ready(pcb, Cause::Admit);
        try_dispatch();
    });
    handlers.register_handler<ContextSwitchCompleted>([this](auto e) {
        observe(e.pid);
        cpu_.finish_switch(engine_, e.pid);
    });
    handlers.register_handler<CpuDispatch>([this](auto e) {
        observe(e.pid);
        dispatch(e.pid);
    });
    handlers.register_handler<CpuSliceEnded>([this](auto e) {
        observe(e.pid);
        end_slice(e.pid);
    });
    handlers.register_handler<IoRequest>([this](auto e) { observe(ProcessId{e.pid}); });
    handlers.register_handler<IoCompleted>([this](auto e) {
        const ProcessId pid{e.pid};
        observe(pid);
        finish_io(pid);
    });
    handlers.register_handler<TimerInterrupt>([this](auto) {
        charge_cpu();
        engine_.pause();
    });
}

void ProcessManager::check_command() const {
    if (engine_.status() == SimulationStatus::Failed) throw std::logic_error("reset failed simulation");
    if (engine_.status() == SimulationStatus::Running) throw std::logic_error("command during dispatch");
}

void ProcessManager::pause_at(Tick timestamp) {
    check_command();
    engine_.schedule(timestamp, TimerInterrupt{});
}

void ProcessManager::reset() {
    engine_.reset();
    table_ = ProcessTable{};
    ready_.clear();
    cpu_ = ContextSwitchManager(cpu_.overhead());
}

void ProcessManager::charge_cpu() {
    if (auto pid = cpu_.running()) cpu_.account(table_.edit(*pid), engine_.now());
}

void ProcessManager::observe(ProcessId pid) {
    charge_cpu();
    table_.edit(pid).event_indices.push_back(engine_.log().size() - 1);
}

void ProcessManager::emit(ProcessId pid, ProcessKind kind, std::optional<ProcessId> related) {
    engine_.schedule(engine_.now(), ProcessEvent{pid, kind, related});
}

ProcessId ProcessManager::create(ProcessConfig config, std::optional<Tick> arrival) {
    check_command();
    return insert(std::move(config), arrival.value_or(engine_.now()), std::nullopt);
}

ProcessId ProcessManager::insert(ProcessConfig config, Tick at, std::optional<ProcessId> parent) {
    if (at < engine_.now()) throw std::invalid_argument("arrival in the past");
    auto& pcb = table_.insert(std::move(config), at, parent);
    emit(pcb.pid, ProcessKind::ProcessCreated, parent);
    pcb.pending_wakeup = engine_.schedule(at, ProcessArrival{number(pcb.pid)});
    return pcb.pid;
}

ProcessControlBlock& ProcessManager::active(ProcessId pid) {
    check_command();
    auto& pcb = table_.edit(pid);
    if (cpu_.running() != pid) throw std::logic_error("operation requires the running process");
    // Another event may precede a slice endpoint at the same virtual timestamp.
    if (pcb.remaining == 0 || (pcb.program.io && !pcb.planned_io_issued &&
                              pcb.pc == pcb.program.io->after_cpu)) {
        throw std::logic_error("process the pending CPU endpoint first");
    }
    return pcb;
}

void ProcessManager::make_ready(ProcessControlBlock& pcb, Cause cause) {
    table_.transition(pcb, cause, engine_.now());
    ready_.enqueue(pcb.pid);
    auto kind = ProcessKind::ProcessUnblocked;
    if (cause == Cause::Admit) kind = ProcessKind::ProcessAdmitted;
    if (cause == Cause::Preempt) kind = ProcessKind::ProcessPreempted;
    emit(pcb.pid, kind);
}

void ProcessManager::try_dispatch() {
    // An external command emits a same-tick notice. Select inside its handler so
    // selector failures and switch deadline errors always stop the kernel.
    if (engine_.status() != SimulationStatus::Running) return;
    if (cpu_.running() || cpu_.target() || ready_.empty()) return;
    const auto pid = selector_ ? selector_(ready_, table_, engine_.now()) : ready_.entries().front();
    if (!ready_.contains(pid)) throw std::logic_error("selector returned a non-ready PID");
    cpu_.select(engine_, pid);
}

void ProcessManager::dispatch(ProcessId pid) {
    auto& pcb = table_.edit(pid);
    if (pcb.state != ProcessState::Ready || !ready_.contains(pid)) {
        throw std::logic_error("dispatch requires a ready process");
    }
    cpu_.start(engine_, pcb);
    if (!ready_.remove(pid)) throw std::logic_error("lost ready process");
    table_.transition(pcb, Cause::Dispatch, engine_.now());
    emit(pid, ProcessKind::ProcessDispatched);
}

void ProcessManager::preempt(ProcessId pid) {
    auto& pcb = active(pid);
    // Publish the replacement work before cancelling the last pending CPU event.
    // This keeps an externally paused kernel paused throughout the command.
    make_ready(pcb, Cause::Preempt);
    cpu_.stop(engine_, pcb, false);
    try_dispatch();
}

void ProcessManager::end_slice(ProcessId pid) {
    auto& pcb = table_.edit(pid);
    if (pcb.remaining == 0) {
        finish(pcb, Cause::Exit, true);
    } else {
        const auto plan = pcb.program.io.value();
        if (plan.after_cpu != pcb.pc || pcb.planned_io_issued) throw std::logic_error("invalid I/O point");
        begin_io(pcb, plan.duration, true);
        pcb.planned_io_issued = true;
    }
}

void ProcessManager::block(ProcessId pid, Tick duration) {
    begin_io(active(pid), duration, false);
}

void ProcessManager::begin_io(ProcessControlBlock& pcb, Tick duration, bool at_endpoint) {
    if (duration <= 0) throw std::invalid_argument("I/O duration must be positive");
    const auto due = checked_deadline(engine_.now(), duration);
    engine_.schedule(engine_.now(), IoRequest{number(pcb.pid)});
    cpu_.stop(engine_, pcb, at_endpoint);
    table_.transition(pcb, Cause::RequestIo, engine_.now());
    emit(pcb.pid, ProcessKind::ProcessBlocked);
    pcb.io_due = due;
    pcb.pending_wakeup = engine_.schedule(due, IoCompleted{number(pcb.pid)});
    try_dispatch();
}

void ProcessManager::finish_io(ProcessId pid) {
    table_.validate_io_completion(pid, engine_.now());
    auto& pcb = table_.edit(pid);
    pcb.pending_wakeup.reset();
    pcb.io_due.reset();
    make_ready(pcb, Cause::IoDone);
    try_dispatch();
}

void ProcessManager::terminate(ProcessId pid) {
    check_command();
    auto& pcb = table_.edit(pid);
    finish(pcb, pcb.state == ProcessState::New ? Cause::Reject : Cause::Kill, false);
}

void ProcessManager::finish(ProcessControlBlock& pcb, Cause cause, bool at_endpoint) {
    if (pcb.state == ProcessState::Terminated) throw std::logic_error("already terminated");
    if (cpu_.target() == pcb.pid) cpu_.cancel_switch(engine_);
    emit(pcb.pid, ProcessKind::ProcessTerminated);
    if (cpu_.running() == pcb.pid) cpu_.stop(engine_, pcb, at_endpoint);
    if (pcb.state == ProcessState::Ready && !ready_.remove(pcb.pid)) {
        throw std::logic_error("lost ready process");
    }
    if (pcb.pending_wakeup && !engine_.cancel(*pcb.pending_wakeup)) {
        throw std::logic_error("missing wakeup");
    }
    pcb.pending_wakeup.reset();
    pcb.io_due.reset();
    pcb.waiting_for.reset();
    table_.transition(pcb, cause, engine_.now());
    notify_parent(pcb);
    try_dispatch();
}
} // namespace kernelx
