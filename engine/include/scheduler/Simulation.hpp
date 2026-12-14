#pragma once
#include "events/SimulationEvent.hpp"
#include "scheduler/Scheduler.hpp"
#include "scheduler/SchedulingMetrics.hpp"

namespace kernelx {
struct Job {
    Tick arrival;
    Tick burst;
    int priority = 0;
    std::optional<IoPlan> io{};
    bool operator==(const Job&) const = default;
};
using Workload = std::vector<Job>;

struct ScheduleConfig {
    Tick quantum = 2;
    Tick switch_cost = 0;
    std::size_t event_limit = 1'000'000;
};

struct SchedulingResult {
    SchedulingAlgorithm algorithm;
    SchedulingMetrics metrics;
    GanttChart chart;
    std::vector<Decision> decisions;
    std::vector<SimulationEvent> history;
    bool operator==(const SchedulingResult&) const = default;
};

[[nodiscard]] Workload scenario(char name);
[[nodiscard]] SchedulingResult simulate(const Workload& jobs, SchedulingAlgorithm algorithm,
                                        ScheduleConfig config = {});
[[nodiscard]] std::vector<SchedulingResult> compare(const Workload& jobs, ScheduleConfig config = {});
} // namespace kernelx
