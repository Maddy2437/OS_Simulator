#include "scheduler/SchedulingPolicy.hpp"
#include <stdexcept>

namespace kernelx {
namespace {
class FcfsPolicy : public ISchedulingPolicy {
public:
    Criterion criterion() const override { return Criterion::Fifo; }
    Tick rank(const ProcessControlBlock&) const override { return 0; }
};

class RoundRobinPolicy final : public FcfsPolicy {
public:
    explicit RoundRobinPolicy(Tick ticks) : ticks_(ticks) {}
    std::optional<Tick> quantum() const override { return ticks_; }
private:
    Tick ticks_;
};

class SjfPolicy : public ISchedulingPolicy {
public:
    Criterion criterion() const override { return Criterion::NextBurst; }
    Tick rank(const ProcessControlBlock& pcb) const override { return pcb.current_burst(); }
};

class SrtfPolicy final : public SjfPolicy {
public:
    Criterion criterion() const override { return Criterion::RemainingBurst; }
    bool preemptive() const override { return true; }
};

class PriorityPolicy final : public ISchedulingPolicy {
public:
    explicit PriorityPolicy(bool interruptible) : interruptible_(interruptible) {}
    Criterion criterion() const override { return Criterion::Priority; }
    Tick rank(const ProcessControlBlock& pcb) const override { return pcb.program.priority; }
    bool preemptive() const override { return interruptible_; }
private:
    bool interruptible_;
};
} // namespace

Choice ISchedulingPolicy::best(const ReadyQueue& ready, const ProcessTable& table) const {
    if (ready.empty()) throw std::logic_error("selection requires a ready process");
    const auto& ids = ready.entries();
    if (criterion() == Criterion::Fifo) return {ids.front(), 0, false};
    Choice winner{ids.front(), rank(table.at(ids.front())), false};
    for (auto it = ids.begin() + 1; it != ids.end(); ++it) {
        const auto key = rank(table.at(*it));
        if (key < winner.rank) winner = {*it, key, false};
        else if (key == winner.rank) winner.tied = true;
    }
    return winner;
}

std::unique_ptr<ISchedulingPolicy> make_policy(SchedulingAlgorithm algorithm, Tick quantum) {
    if (quantum <= 0) throw std::invalid_argument("quantum must be positive");
    using enum SchedulingAlgorithm;
    switch (algorithm) {
    case Fcfs: return std::make_unique<FcfsPolicy>();
    case Sjf: return std::make_unique<SjfPolicy>();
    case Srtf: return std::make_unique<SrtfPolicy>();
    case RoundRobin: return std::make_unique<RoundRobinPolicy>(quantum);
    case Priority: return std::make_unique<PriorityPolicy>(false);
    case PreemptivePriority: return std::make_unique<PriorityPolicy>(true);
    }
    throw std::invalid_argument("unknown scheduling algorithm");
}

std::string_view to_string(SchedulingAlgorithm algorithm) {
    using enum SchedulingAlgorithm;
    switch (algorithm) {
    case Fcfs: return "fcfs";
    case Sjf: return "sjf";
    case Srtf: return "srtf";
    case RoundRobin: return "rr";
    case Priority: return "priority";
    case PreemptivePriority: return "priority-preemptive";
    }
    throw std::invalid_argument("unknown scheduling algorithm");
}
} // namespace kernelx
