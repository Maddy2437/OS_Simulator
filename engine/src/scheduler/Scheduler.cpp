#include "scheduler/Scheduler.hpp"
#include <sstream>
#include <stdexcept>

namespace kernelx {
Scheduler::Scheduler(SchedulingAlgorithm algorithm, Tick quantum)
    : algorithm_(algorithm), policy_(make_policy(algorithm, quantum)) {}

ProcessId Scheduler::choose(Tick now, const ReadyQueue& ready, const ProcessTable& table,
                            std::optional<ProcessId> running) {
    const auto best = policy_->best(ready, table);
    const auto rule = policy_->criterion();
    if (!running) {
        decisions_.push_back({now, algorithm_, Action::Select, rule, best.pid, best.rank, best.tied});
        return best.pid;
    }
    if (!preemptive()) throw std::logic_error("unexpected interruption");
    const auto current = policy_->rank(table.at(*running));
    if (best.rank >= current) {
        decisions_.push_back({now, algorithm_, Action::Continue, rule, *running, current,
                              best.rank == current, best.pid, best.rank});
        return *running;
    }
    decisions_.push_back({now, algorithm_, Action::Preempt, rule, best.pid, best.rank,
                          best.tied, running, current});
    return best.pid;
}

ProcessId Scheduler::confirm(Tick now, const ReadyQueue& ready, const ProcessTable& table,
                             ProcessId reserved) {
    if (!preemptive()) return reserved;
    const auto best = policy_->best(ready, table);
    const auto prior = policy_->rank(table.at(reserved));
    if (best.rank >= prior) return reserved;
    decisions_.push_back({now, algorithm_, Action::Redirect, policy_->criterion(), best.pid,
                          best.rank, best.tied, reserved, prior});
    return best.pid;
}

void Scheduler::expired(Tick now, ProcessId pid) {
    decisions_.push_back({now, algorithm_, Action::Requeue, Criterion::Quantum, pid, quantum().value()});
}

std::string explain(const Decision& d) {
    std::ostringstream out;
    const auto pid = number(d.pid);
    if (d.action == Action::Requeue) {
        out << "P" << pid << " exhausted its " << d.value << "-tick quantum and joined the ready tail.";
        return out.str();
    }
    const auto key = [rule = d.criterion]() -> std::string_view {
        switch (rule) {
        case Criterion::NextBurst: return "next CPU burst";
        case Criterion::RemainingBurst: return "remaining CPU burst";
        case Criterion::Priority: return "priority number";
        case Criterion::Fifo: return "queue position";
        case Criterion::Quantum: return "quantum";
        }
        throw std::logic_error("unknown criterion");
    }();
    if (d.action == Action::Continue) {
        out << "Kept P" << pid << " because P" << number(d.other.value()) << " has no smaller "
            << key << " (" << d.other_value.value() << " >= " << d.value << ").";
        return out.str();
    }
    if (d.action == Action::Select) {
        out << "Selected P" << pid << " because it ";
        if (d.criterion == Criterion::Fifo) out << "was first in the ready queue.";
        else out << "had the smallest " << key << " (" << d.value << ").";
    } else {
        out << (d.action == Action::Preempt ? "Preempted P" : "Redirected the switch from P")
            << number(d.other.value()) << " because P" << pid << " has a smaller " << key
            << " (" << d.value << " < " << d.other_value.value() << ").";
    }
    if (d.tied) out << " Ready order broke the tie.";
    return out.str();
}
} // namespace kernelx
