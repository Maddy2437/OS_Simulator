#include "scheduler/GanttChart.hpp"
#include "process/ProcessManager.hpp"
#include <stdexcept>

namespace kernelx {
GanttChart gantt_chart(const ProcessManager& os) {
    return gantt_chart(os.kernel().now(), os.kernel().history(), os.cpu().slices(),
                       os.cpu().slice_start(), os.cpu().running());
}

GanttChart gantt_chart(Tick end, std::span<const SimulationEvent> events,
                       std::span<const CpuSlice> slices, std::optional<Tick> start,
                       std::optional<ProcessId> running) {
    using enum SegmentType;
    GanttChart chart;
    Tick cursor = 0;
    const auto append = [&](GanttSegment segment) {
        if (segment.start < cursor || segment.end < segment.start || segment.end > end) {
            throw std::logic_error("invalid CPU timeline");
        }
        if (segment.start > cursor) chart.segments.push_back({cursor, segment.start, Idle});
        if (segment.end != segment.start) chart.segments.push_back(segment);
        cursor = segment.end;
    };

    // Merge the two already ordered streams. A switch closes before its CPU slice.
    auto slice = slices.begin();
    const auto flush_cpu = [&](Tick until) {
        while (slice != slices.end() && slice->end <= until) {
            append({slice->start, slice->end, ProcessExecution, slice->pid});
            ++slice;
        }
    };
    std::optional<GanttSegment> pending;
    for (const auto& event : events) {
        const auto at = event.timestamp();
        const auto* notice = std::get_if<ProcessEvent>(&event.payload());
        if (notice && notice->kind == ProcessKind::ContextSwitchStarted) {
            if (pending) throw std::logic_error("overlapping switches");
            flush_cpu(at);
            pending = GanttSegment{at, at, ContextSwitch, {}, notice->related(), notice->pid};
        }
        const auto* completed = std::get_if<ContextSwitchCompleted>(&event.payload());
        if (completed || (notice && notice->kind == ProcessKind::ContextSwitchCancelled)) {
            if (!pending) {
                // A reservation can be cancelled between completion and CpuDispatch.
                if (completed) throw std::logic_error("switch completion without start");
                continue;
            }
            if (completed && pending->reserved != completed->pid) throw std::logic_error("wrong target");
            if (completed && pending->from && pending->from != pending->reserved) ++chart.switches;
            pending->end = at;
            append(*pending);
            pending.reset();
        }
    }
    if (pending) {
        pending->end = end;
        append(*pending);
    }
    flush_cpu(end);
    if (slice != slices.end()) throw std::logic_error("slice beyond current time");
    if (start) append({*start, end, ProcessExecution, running});
    if (cursor < end) append({cursor, end, Idle});
    return chart;
}
} // namespace kernelx
