#pragma once
#include "scheduler/SchedulingPolicy.hpp"

namespace kernelx {
enum class Action { Select, Preempt, Continue, Requeue, Redirect };
struct Decision {
    Tick at;
    SchedulingAlgorithm algorithm;
    Action action;
    Criterion criterion;
    ProcessId pid;
    Tick value;
    bool tied = false;
    std::optional<ProcessId> other{};
    std::optional<Tick> other_value{};
    bool operator==(const Decision&) const = default;
};
[[nodiscard]] std::string explain(const Decision& decision);

class Scheduler {
public:
    explicit Scheduler(SchedulingAlgorithm algorithm, Tick quantum = 2);
    [[nodiscard]] bool preemptive() const { return policy_->preemptive(); }
    [[nodiscard]] auto quantum() const { return policy_->quantum(); }
    [[nodiscard]] const auto& decisions() const noexcept { return decisions_; }
    void reset() { decisions_.clear(); }

    [[nodiscard]] ProcessId choose(Tick now, const ReadyQueue& ready, const ProcessTable& table,
                                   std::optional<ProcessId> running);
    [[nodiscard]] ProcessId confirm(Tick now, const ReadyQueue& ready, const ProcessTable& table,
                                    ProcessId reserved);
    void expired(Tick now, ProcessId pid);

private:
    friend class StateCodec;
    SchedulingAlgorithm algorithm_;
    std::unique_ptr<ISchedulingPolicy> policy_;
    std::vector<Decision> decisions_;
};
} // namespace kernelx
