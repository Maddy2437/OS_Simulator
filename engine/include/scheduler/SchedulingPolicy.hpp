#pragma once
#include "process/ProcessTable.hpp"
#include "process/ReadyQueue.hpp"
#include <array>
#include <memory>

namespace kernelx {
enum class SchedulingAlgorithm { Fcfs, Sjf, Srtf, RoundRobin, Priority, PreemptivePriority };
inline constexpr std::array algorithms{
    SchedulingAlgorithm::Fcfs, SchedulingAlgorithm::Sjf, SchedulingAlgorithm::Srtf,
    SchedulingAlgorithm::RoundRobin, SchedulingAlgorithm::Priority, SchedulingAlgorithm::PreemptivePriority
};
[[nodiscard]] std::string_view to_string(SchedulingAlgorithm algorithm);

enum class Criterion { Fifo, NextBurst, RemainingBurst, Priority, Quantum };
struct Choice {
    ProcessId pid;
    Tick rank;
    bool tied;
};

// Policies only read live PCBs. A smaller key wins, with stable ready order.
class ISchedulingPolicy {
public:
    virtual ~ISchedulingPolicy() = default;
    [[nodiscard]] virtual Criterion criterion() const = 0;
    [[nodiscard]] virtual Tick rank(const ProcessControlBlock& pcb) const = 0;
    [[nodiscard]] virtual bool preemptive() const { return false; }
    [[nodiscard]] virtual std::optional<Tick> quantum() const { return {}; }
    [[nodiscard]] Choice best(const ReadyQueue& ready, const ProcessTable& table) const;
};

[[nodiscard]] std::unique_ptr<ISchedulingPolicy> make_policy(SchedulingAlgorithm algorithm, Tick quantum);
} // namespace kernelx
