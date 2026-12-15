#include "process/ProcessManager.hpp"
#include <stdexcept>
#include <utility>

namespace kernelx {
ProcessManager::ProcessManager(Tick switch_cost, ReadySelector selector, MemoryConfig config)
    : cpu_(switch_cost), selector_(std::move(selector)), memory_(engine_, config) {
    auto& handlers = engine_.dispatcher();
    handlers.register_handler<MemoryEvent>([this](const auto& e) {
        if (e.kind == MemoryKind::AccessRequested) {
            // Access can append details, so copy the request before dispatch.
            const auto request = std::get<AccessRequest>(memory_.detail(e));
            if (memory_.has_space(e.subject)) observe(e.subject);
            else charge_cpu();
            (void)memory_.access(e.subject, request.address, request.type);
            return;
        }
        // A PID missing at access time may have been created before notice delivery.
        const auto* access = std::get_if<TranslationResult>(&memory_.detail(e));
        if (access && access->status == TranslationStatus::InvalidSpace) charge_cpu();
        else observe(e.subject);
    });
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
        const auto next = scheduler_ ? scheduler_->confirm(engine_.now(), ready_, table_, e.pid) : e.pid;
        cpu_.finish_switch(engine_, e.pid, next);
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

ProcessManager::ProcessManager(Scheduler scheduler, Tick switch_cost, MemoryConfig config)
    : ProcessManager(switch_cost, {}, config) {
    scheduler_.emplace(std::move(scheduler));
    cpu_.quantum_ = scheduler_->quantum();
    engine_.dispatcher().register_handler<SchedulingPoint>([this](auto) {
        charge_cpu();
        decision_pending_ = false;
        schedule_cpu();
    });
    engine_.dispatcher().register_handler<QuantumExpired>([this](auto e) {
        observe(e.pid);
        if (cpu_.running() != e.pid) throw std::logic_error("stale quantum");
        expired_ = true;
        request_decision();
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
    memory_.reset();
    table_ = ProcessTable{};
    ready_.clear();
    cpu_ = ContextSwitchManager(cpu_.overhead());
    decision_pending_ = expired_ = false;
    if (scheduler_) {
        scheduler_->reset();
        cpu_.quantum_ = scheduler_->quantum();
    }
}

void ProcessManager::charge_cpu() {
    if (auto pid = cpu_.running()) cpu_.account(table_.edit(*pid), engine_.now());
}

void ProcessManager::observe(ProcessId pid) {
    charge_cpu();
    table_.edit(pid).event_indices.push_back(engine_.log().size() - 1);
}

void ProcessManager::emit(ProcessId pid, ProcessKind kind, std::optional<ProcessId> related,
                          std::optional<MemoryKind> space_change) {
    engine_.schedule(engine_.now(), ProcessEvent{pid, kind, related, space_change});
}

ProcessId ProcessManager::create(ProcessConfig config, std::optional<Tick> arrival) {
    check_command();
    return insert(std::move(config), arrival.value_or(engine_.now()), std::nullopt);
}

ProcessId ProcessManager::insert(ProcessConfig config, Tick at, std::optional<ProcessId> parent) {
    if (at < engine_.now()) throw std::invalid_argument("arrival in the past");
    (void)memory_.config().limit_for(config.memory_bytes);
    auto& pcb = table_.insert(std::move(config), at, parent);
    const auto created = memory_.create_space(pcb.pid, pcb.program.memory_bytes);
    emit(pcb.pid, ProcessKind::ProcessCreated, parent, created);
    pcb.pending_wakeup = engine_.schedule(at, ProcessArrival{number(pcb.pid)});
    return pcb.pid;
}

ProcessControlBlock& ProcessManager::active(ProcessId pid) {
    check_command();
    auto& pcb = table_.edit(pid);
    if (cpu_.running() != pid) throw std::logic_error("operation requires the running process");
    // Another event may precede a slice endpoint at the same virtual timestamp.
    const bool quantum_due = cpu_.quantum_ && engine_.now() - cpu_.started_at_ >= *cpu_.quantum_;
    if (expired_ || quantum_due || pcb.current_burst() == 0) {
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
    if (cause == Cause::Preempt || !scheduler_ || !scheduler_->preemptive()) return;
    if (cpu_.running()) {
        request_decision();
    } else if (const auto target = cpu_.target()) {
        // A dynamically inserted arrival may run after switch completion but
        // before dispatch. Keep the dispatch event's PID and CPU owner aligned.
        const auto pending = engine_.pending_event(cpu_.pending_);
        if (!pending || !std::holds_alternative<CpuDispatch>(pending->payload())) return;
        const auto next = scheduler_->confirm(engine_.now(), ready_, table_, *target);
        if (next == *target) return;
        if (!engine_.cancel(cpu_.pending_)) throw std::logic_error("lost pending dispatch");
        cpu_.finish_switch(engine_, *target, next);
    }
}

void ProcessManager::try_dispatch() {
    // An external command emits a same-tick notice. Select inside its handler so
    // selector failures and switch deadline errors always stop the kernel.
    if (engine_.status() != SimulationStatus::Running) return;
    if (cpu_.running() || cpu_.target() || ready_.empty()) return;
    if (scheduler_) return request_decision();
    const auto pid = selector_ ? selector_(ready_, table_, engine_.now()) : ready_.entries().front();
    if (!ready_.contains(pid)) throw std::logic_error("selector returned a non-ready PID");
    cpu_.select(engine_, pid);
}

void ProcessManager::request_decision() {
    if (decision_pending_) return;
    // Follow the same-tick arrivals, wakeups and endpoints already on the heap.
    engine_.schedule(engine_.now(), SchedulingPoint{});
    decision_pending_ = true;
}

void ProcessManager::schedule_cpu() {
    const auto now = engine_.now();
    if (expired_) {
        auto& owner = table_.edit(cpu_.running().value());
        cpu_.stop(engine_, owner, true);
        make_ready(owner, Cause::Preempt);
        scheduler_->expired(now, owner.pid);
        expired_ = false;
    }
    if (ready_.empty() || cpu_.target()) return;
    const auto running = cpu_.running();
    const auto next = scheduler_->choose(now, ready_, table_, running);
    if (next == running) return;
    if (running) {
        auto& owner = table_.edit(*running);
        cpu_.stop(engine_, owner, false);
        make_ready(owner, Cause::Preempt);
    }
    cpu_.select(engine_, next);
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
    const auto destroyed = memory_.destroy_space(pcb.pid);
    emit(pcb.pid, ProcessKind::ProcessTerminated, {}, destroyed);
    if (cpu_.running() == pcb.pid) {
        cpu_.stop(engine_, pcb, at_endpoint || expired_);
        expired_ = false;
    }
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
