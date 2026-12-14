#include "scheduler/Simulation.hpp"
#include "process/ProcessManager.hpp"
#include <stdexcept>
#include <utility>

namespace kernelx {
Workload scenario(char name) {
    switch (name) {
    case 'A': return {{0, 5, 3}, {1, 3, 1}, {2, 8, 2}, {3, 2, 4}};
    case 'B': return {{3, 4, 2}, {10, 2, 1}};
    case 'C': return {{0, 5, 3}, {0, 2, 1}, {0, 4, 2}};
    case 'D': return {{0, 10, 3}, {2, 2, 1}, {4, 1, 2}};
    case 'E': return {{0, 7, 2}, {1, 5, 1}, {2, 3, 3}};
    case 'F': return {{0, 6, 1, IoPlan{2, 3}}, {1, 4, 3}, {3, 5, 2}};
    default: throw std::invalid_argument("expected scenario A through F");
    }
}

SchedulingResult simulate(const Workload& jobs, SchedulingAlgorithm algorithm, ScheduleConfig config) {
    ProcessManager os{Scheduler{algorithm, config.quantum}, config.switch_cost};
    for (const auto& job : jobs) {
        auto name = std::string("P") + std::to_string(os.table().size() + 1);
        os.create({std::move(name), job.burst, job.priority, 0, job.io}, job.arrival);
    }
    os.run_for(config.event_limit);
    if (os.kernel().pending()) throw std::length_error("scheduling event budget exhausted");
    auto chart = gantt_chart(os);
    auto metrics = measure(os, chart);
    if (metrics.completed != jobs.size()) throw std::logic_error("unfinished workload");
    return {algorithm, std::move(metrics), std::move(chart), os.scheduler()->decisions(),
            os.kernel().history()};
}

std::vector<SchedulingResult> compare(const Workload& jobs, ScheduleConfig config) {
    std::vector<SchedulingResult> results;
    results.reserve(algorithms.size());
    for (const auto algorithm : algorithms) results.push_back(simulate(jobs, algorithm, config));
    return results;
}
} // namespace kernelx
