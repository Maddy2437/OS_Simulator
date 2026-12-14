#include "debugger/ExecutionHistory.hpp"
#include <algorithm>
#include <stdexcept>

namespace kernelx {
bool HistoryEntry::involves(ProcessId pid) const {
    if (subject == pid) return true;
    if (const auto* e = std::get_if<ProcessEvent>(&event.payload()); e && e->related() == pid) return true;
    if (memory) {
        if (const auto* change = std::get_if<ReplacementInfo>(&*memory)) {
            if (change->victim.page.pid == pid || change->incoming.pid == pid) return true;
        }
    }
    for (const auto& t : transitions) if (t.pid == pid) return true;
    for (const auto& d : decisions) if (d.pid == pid || d.other == pid) return true;
    for (const auto& slice : closed_slices) if (slice.pid == pid) return true;
    return false;
}

bool HistoryEntry::scheduling() const {
    const auto& payload = event.payload();
    if (!decisions.empty() || !closed_slices.empty()) return true;
    if (const auto* p = std::get_if<ProcessEvent>(&payload)) {
        using enum ProcessKind;
        return p->kind == ContextSwitchStarted || p->kind == ContextSwitchCancelled ||
               p->kind == ProcessPreempted || p->kind == ProcessDispatched;
    }
    return std::holds_alternative<CpuDispatch>(payload) || std::holds_alternative<SchedulingPoint>(payload) ||
           std::holds_alternative<QuantumExpired>(payload) || std::holds_alternative<CpuSliceEnded>(payload) ||
           std::holds_alternative<ContextSwitchCompleted>(payload);
}

const HistoryEntry& ExecutionHistory::at(EventPosition position) const {
    if (!count(position)) throw std::out_of_range("no event at initial position");
    return entries_.at(count(position) - 1);
}

EventPosition ExecutionHistory::by_sequence(Sequence seq) const {
    for (const auto& row : entries_) if (row.event.sequence() == seq) return row.position;
    throw std::out_of_range("sequence was not executed");
}

EventPosition ExecutionHistory::through(Tick time) const {
    if (time < 0) throw std::out_of_range("negative timeline time");
    const auto after = std::ranges::upper_bound(entries_, time, {}, [](const auto& entry) {
        return entry.event.timestamp();
    });
    return EventPosition{static_cast<std::size_t>(after - entries_.begin())};
}

std::vector<EventPosition> ExecutionHistory::filter(EventFilter kind, std::optional<ProcessId> pid) const {
    std::vector<EventPosition> result;
    for (const auto& row : entries_) {
        if (pid && !row.involves(*pid)) continue;
        if (kind == EventFilter::Memory && !memory_kind(row.event.payload())) continue;
        if (kind == EventFilter::Scheduling && !row.scheduling()) continue;
        if (kind == EventFilter::Transitions && row.transitions.empty()) continue;
        result.push_back(row.position);
    }
    return result;
}
} // namespace kernelx
