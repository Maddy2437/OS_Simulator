#pragma once
#include "debugger/SimulationSnapshot.hpp"
#include "scheduler/GanttChart.hpp"

namespace kernelx {
template<class T>
struct Change {
    T before, after;
    [[nodiscard]] bool changed() const { return before != after; }
};

template<class Key, class Value>
using MapChanges = std::map<Key, Change<std::optional<Value>>>;

// Retain the two differing tails so comparisons also work in reverse and across branches.
template<class T>
struct SequenceDiff {
    std::size_t common{};
    std::vector<T> removed, added;
};

struct StateDiff {
    bool identical{};
    Change<SimulationState> kernel;
    Change<Sequence> last_issued;
    Change<std::deque<ProcessId>> ready;
    std::vector<ProcessId> created, terminated, removed;
    MapChanges<ProcessId, ProcessImage> processes;
    Change<std::optional<ProcessId>> running, target;
    Change<std::size_t> switches;
    SequenceDiff<GanttSegment> segments;
    SequenceDiff<Decision> decisions;
    Change<MemoryPerformance> performance;
    Change<MemoryStatistics> statistics;
    MapChanges<FrameId, FrameOwner> frames;
    MapChanges<FrameOwner, PageTableEntry> pages;
    MapChanges<FrameOwner, TlbEntry> translations;
    MapChanges<FrameOwner, ResidencyAge> residency;
    Change<std::size_t> optimal_cursor;
    SequenceDiff<PageFault> faults;
};

[[nodiscard]] StateDiff compare_states(const SimulationSnapshot& a, const SimulationSnapshot& b);
} // namespace kernelx
