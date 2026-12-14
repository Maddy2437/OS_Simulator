#pragma once
#include "core/SimulationClock.hpp"
#include "process/ProcessId.hpp"
#include <optional>
#include <vector>

namespace kernelx {
class ProcessManager;
enum class SegmentType { ProcessExecution, Idle, ContextSwitch };

struct GanttSegment {
    Tick start;
    Tick end;
    SegmentType type;
    std::optional<ProcessId> pid{}; // Running PID only.
    std::optional<ProcessId> from{};
    std::optional<ProcessId> reserved{};
    bool operator==(const GanttSegment&) const = default;
};

struct GanttChart {
    std::vector<GanttSegment> segments;
    std::size_t switches = 0; // Includes completed zero-cost handoffs.
    bool operator==(const GanttChart&) const = default;
};

[[nodiscard]] GanttChart gantt_chart(const ProcessManager& os);
} // namespace kernelx
