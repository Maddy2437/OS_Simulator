#include "scheduler/SchedulingMetrics.hpp"
#include "process/ProcessManager.hpp"
#include <stdexcept>

namespace kernelx {
namespace {
Tick blocked_time(const ProcessControlBlock& pcb, Tick now) {
    Tick total = 0;
    Tick since = 0;
    for (const auto& change : pcb.transitions) {
        if (change.to == ProcessState::Blocked) since = change.at;
        if (change.from == ProcessState::Blocked) total += change.at - since;
    }
    if (pcb.state == ProcessState::Blocked) total += now - since;
    return total;
}
} // namespace

SchedulingMetrics measure(const ProcessManager& os, const GanttChart& chart) {
    SchedulingMetrics m;
    m.elapsed = os.kernel().now();
    m.switches = chart.switches;
    Tick cursor = 0;
    for (const auto& s : chart.segments) {
        if (s.start != cursor || s.end <= s.start || s.end > m.elapsed) {
            throw std::logic_error("timeline gap or overlap");
        }
        const Tick duration = s.end - s.start;
        switch (s.type) {
        case SegmentType::ProcessExecution: m.cpu += duration; break;
        case SegmentType::Idle: m.idle += duration; break;
        case SegmentType::ContextSwitch: m.switching += duration; break;
        }
        cursor = s.end;
    }
    if (cursor != m.elapsed) throw std::logic_error("incomplete timeline");

    long double waiting = 0, turnaround = 0, response = 0;
    Tick accounted = 0;
    for (const auto& [pid, pcb] : os.table().entries()) {
        ProcessMetrics row{pid, pcb.arrival, pcb.cpu_time, blocked_time(pcb, m.elapsed),
                           pcb.waiting_at(m.elapsed)};
        accounted += row.cpu;
        if (pcb.first_dispatch) row.response = *pcb.first_dispatch - pcb.arrival;
        if (pcb.completion && pcb.transitions.back().cause == Cause::Exit) {
            row.completion = pcb.completion;
            row.turnaround = pcb.turnaround();
            if (!row.response || row.turnaround != row.waiting + row.cpu + row.blocked) {
                throw std::logic_error("process accounting mismatch");
            }
            ++m.completed;
            waiting += row.waiting;
            turnaround += *row.turnaround;
            response += *row.response;
        }
        m.processes.push_back(row);
    }
    if (accounted != m.cpu) throw std::logic_error("CPU time disagrees with process table");
    if (m.completed) {
        m.average_waiting = static_cast<double>(waiting / m.completed);
        m.average_turnaround = static_cast<double>(turnaround / m.completed);
        m.average_response = static_cast<double>(response / m.completed);
    }
    if (m.elapsed) {
        m.utilization = 100.0 * static_cast<double>(m.cpu) / static_cast<double>(m.elapsed);
        m.throughput = static_cast<double>(m.completed) / static_cast<double>(m.elapsed);
    }
    return m;
}
} // namespace kernelx
