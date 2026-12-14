#include "process/ProcessTable.hpp"
#include <limits>
#include <stdexcept>
#include <utility>

namespace kernelx {
std::string_view to_string(ProcessState state) noexcept {
    switch (state) {
    case ProcessState::New: return "New";
    case ProcessState::Ready: return "Ready";
    case ProcessState::Running: return "Running";
    case ProcessState::Blocked: return "Blocked";
    case ProcessState::Terminated: return "Terminated";
    }
    return "Unknown";
}

ProcessState next_state(ProcessState current, Cause cause) {
    using S = ProcessState;
    switch (current) {
    case S::New:
        if (cause == Cause::Admit) return S::Ready;
        if (cause == Cause::Reject) return S::Terminated;
        break;
    case S::Ready:
        if (cause == Cause::Dispatch) return S::Running;
        if (cause == Cause::Kill) return S::Terminated;
        break;
    case S::Running:
        if (cause == Cause::Preempt) return S::Ready;
        if (cause == Cause::RequestIo || cause == Cause::Wait) return S::Blocked;
        if (cause == Cause::Exit || cause == Cause::Kill) return S::Terminated;
        break;
    case S::Blocked:
        if (cause == Cause::IoDone || cause == Cause::ChildExit) return S::Ready;
        if (cause == Cause::Kill) return S::Terminated;
        break;
    case S::Terminated: break;
    }
    throw std::logic_error("illegal process transition");
}

void ProcessConfig::validate() const {
    if (name.find_first_not_of(" \t\n\r") == std::string::npos || burst <= 0) {
        throw std::invalid_argument("expected a process name and a positive CPU burst");
    }
    if (io && (io->duration <= 0 || io->after_cpu <= 0 || io->after_cpu >= burst)) {
        throw std::invalid_argument("I/O requires a positive duration and a point inside the burst");
    }
}

ProcessControlBlock::ProcessControlBlock(ProcessId id, std::optional<ProcessId> parent_id,
                                         ProcessConfig config, Tick at)
    : pid(id), parent(parent_id), program(std::move(config)), arrival(at), remaining(program.burst) {
    program.validate();
    if (at < 0 || number(pid) <= 0 || (parent && (number(*parent) <= 0 || *parent == pid))) {
        throw std::invalid_argument("invalid process identity or arrival");
    }
}

std::optional<Tick> ProcessControlBlock::turnaround() const noexcept {
    if (!completion || *completion < arrival) return std::nullopt;
    return *completion - arrival;
}

Tick ProcessControlBlock::waiting_at(Tick now) const {
    if (!ready_since) return waiting_time;
    if (now < *ready_since) throw std::invalid_argument("time before ready entry");
    return waiting_time + (now - *ready_since);
}

ProcessControlBlock& ProcessTable::insert(ProcessConfig config, Tick at, std::optional<ProcessId> parent) {
    if (next_pid_ > std::numeric_limits<int>::max()) throw std::overflow_error("PID space exhausted");
    const auto pid = ProcessId{static_cast<int>(next_pid_)};
    auto [it, inserted] = rows_.try_emplace(pid, pid, parent, std::move(config), at);
    if (!inserted) throw std::logic_error("duplicate PID");
    ++next_pid_;
    return it->second;
}

void ProcessTable::validate_io_completion(ProcessId pid, Tick at) const {
    const auto& pcb = rows_.at(pid);
    if (pcb.state != ProcessState::Blocked || pcb.io_due != at || !pcb.pending_wakeup) {
        throw std::logic_error("no matching I/O completion");
    }
}

void ProcessTable::transition(ProcessControlBlock& pcb, Cause cause, Tick now) {
    const auto next = next_state(pcb.state, cause);
    pcb.transitions.push_back({now, pcb.state, next, cause});
    if (pcb.state == ProcessState::Ready) {
        pcb.waiting_time = pcb.waiting_at(now);
        pcb.ready_since.reset();
    }
    if (next == ProcessState::Ready) pcb.ready_since = now;
    if (next == ProcessState::Running) {
        if (!pcb.first_dispatch) pcb.first_dispatch = now;
        pcb.last_dispatch = now;
    }
    if (next == ProcessState::Terminated) pcb.completion = now;
    pcb.state = next;
}
} // namespace kernelx
