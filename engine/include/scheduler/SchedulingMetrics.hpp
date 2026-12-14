#pragma once
#include "scheduler/GanttChart.hpp"

namespace kernelx {
struct ProcessMetrics {
    ProcessId pid;
    Tick arrival;
    Tick cpu;
    Tick blocked;
    Tick waiting;
    std::optional<Tick> completion{};
    std::optional<Tick> turnaround{};
    std::optional<Tick> response{};
    bool operator==(const ProcessMetrics&) const = default;
};

struct SchedulingMetrics {
    std::vector<ProcessMetrics> processes;
    Tick elapsed = 0;
    Tick cpu = 0;
    Tick idle = 0;
    Tick switching = 0;
    std::size_t completed = 0;
    std::size_t switches = 0;
    double average_waiting = 0;
    double average_turnaround = 0;
    double average_response = 0;
    double utilization = 0;
    double throughput = 0;
    bool operator==(const SchedulingMetrics&) const = default;
};

[[nodiscard]] SchedulingMetrics measure(const ProcessManager& os, const GanttChart& chart);
} // namespace kernelx
