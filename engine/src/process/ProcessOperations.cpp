#include "process/ProcessManager.hpp"
#include <stdexcept>
#include <utility>

namespace kernelx {
ProcessId ProcessManager::fork(ProcessId parent) {
    const auto& caller = active(parent);
    const auto id = insert(caller.program, engine_.now(), parent);
    auto& child = table_.edit(id);
    child.pc = caller.pc;
    child.remaining = caller.remaining;
    child.planned_io_issued = caller.planned_io_issued;
    emit(parent, ProcessKind::ProcessForked, id);
    return id;
}

void ProcessManager::exec(ProcessId pid, ProcessConfig replacement) {
    auto& caller = active(pid);
    (void)memory_.config().limit_for(replacement.memory_bytes);
    cpu_.replace_program(engine_, caller, std::move(replacement));
    memory_.replace_space(pid, caller.program.memory_bytes);
    if (scheduler_ && scheduler_->preemptive() && !ready_.empty()) request_decision();
}

void ProcessManager::wait(ProcessId parent, ProcessId child) {
    auto& caller = active(parent);
    const auto& target = get(child);
    if (target.parent != parent) throw std::invalid_argument("wait requires a direct child");
    emit(parent, ProcessKind::ChildWait, child);
    if (target.state == ProcessState::Terminated) return;
    cpu_.stop(engine_, caller, false);
    caller.waiting_for = child;
    table_.transition(caller, Cause::Wait, engine_.now());
    emit(parent, ProcessKind::ProcessBlocked, child);
    try_dispatch();
}

void ProcessManager::notify_parent(const ProcessControlBlock& child) {
    if (!child.parent) return;
    auto& parent = table_.edit(*child.parent);
    if (parent.state == ProcessState::Blocked && parent.waiting_for == child.pid) {
        parent.waiting_for.reset();
        make_ready(parent, Cause::ChildExit);
    }
}

void ProcessManager::exit(ProcessId pid) {
    finish(active(pid), Cause::Exit, false);
}
} // namespace kernelx
