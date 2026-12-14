#pragma once
#include "debugger/SnapshotManager.hpp"

namespace kernelx {
struct ProcessTransition {
    ProcessId pid;
    Transition change;
    bool operator==(const ProcessTransition&) const = default;
};

// Derived from the kernel record and the changes produced by this one dispatch.
struct HistoryEntry {
    BranchId origin;
    EventPosition position;
    SimulationEvent event;
    EventOutcome outcome;
    std::optional<ProcessId> subject;
    std::optional<MemoryDetail> memory;
    std::vector<ProcessTransition> transitions;
    std::vector<Decision> decisions;
    std::vector<CpuSlice> closed_slices;
    [[nodiscard]] bool involves(ProcessId pid) const;
    [[nodiscard]] bool scheduling() const;
    bool operator==(const HistoryEntry&) const = default;
};

enum class EventFilter { All, Memory, Scheduling, Transitions };
class ExecutionHistory {
public:
    [[nodiscard]] const auto& entries() const noexcept { return entries_; }
    [[nodiscard]] EventPosition end() const noexcept { return EventPosition{entries_.size()}; }
    [[nodiscard]] const HistoryEntry& at(EventPosition position) const;
    [[nodiscard]] EventPosition by_sequence(Sequence sequence) const;
    [[nodiscard]] EventPosition through(Tick time) const;
    [[nodiscard]] std::vector<EventPosition> filter(EventFilter kind,
                                                    std::optional<ProcessId> pid = {}) const;

private:
    friend class DebuggerController;
    std::vector<HistoryEntry> entries_;
};

class EventReplayer {
public:
    [[nodiscard]] static HistoryEntry execute(ProcessManager& os, BranchId origin);
    static void replay(ProcessManager& os, const HistoryEntry& expected);
};
} // namespace kernelx
