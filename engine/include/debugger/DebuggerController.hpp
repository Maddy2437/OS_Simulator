#pragma once
#include "debugger/ExecutionHistory.hpp"
#include "debugger/StateDiff.hpp"

namespace kernelx {
struct AddJob { ProcessConfig program; std::optional<Tick> arrival{}; };
struct TerminateJob { ProcessId pid; };
struct ScheduleAccess { Tick at; ProcessId pid; VirtualAddress address; AccessType type; };
struct ProtectPage { ProcessId pid; VirtualPage page; Permissions permissions; };
using BranchEdit = std::variant<AddJob, TerminateJob, ScheduleAccess, ProtectPage>;

struct BranchMetadata {
    BranchId id;
    std::string name;
    std::optional<BranchId> parent;
    EventPosition fork;
};
struct TimelinePoint {
    EventPosition position;
    Tick time;
    Sequence sequence;
    BranchId origin;
};
struct Timeline {
    BranchMetadata branch;
    EventPosition cursor;
    std::optional<EventPosition> completion;
    std::vector<TimelinePoint> points;
    std::vector<SnapshotMetadata> checkpoints;
    std::vector<EventPosition> edits;
};

class DebuggerController {
public:
    // Start from the configured, unexecuted scenario. The caller retains its original instance.
    explicit DebuggerController(const ProcessManager& scenario, std::string name = "simulation",
                                std::size_t interval = 50);
    [[nodiscard]] const ProcessManager& simulation() const noexcept { return *live_; }
    [[nodiscard]] EventPosition position() const noexcept { return EventPosition{live_->kernel().log().size()}; }
    [[nodiscard]] BranchId active_branch() const noexcept { return active_; }
    [[nodiscard]] const ExecutionHistory& history() const { return history(active_); }
    [[nodiscard]] const ExecutionHistory& history(BranchId id) const { return branches_.at(id).history; }
    [[nodiscard]] const SnapshotManager& snapshots() const noexcept { return snapshots_; }
    [[nodiscard]] Timeline timeline() const;
    [[nodiscard]] std::vector<BranchMetadata> branches() const;
    [[nodiscard]] StateDiff compare(SnapshotId a, SnapshotId b) const;
    SnapshotId checkpoint();
    void restore(SnapshotId id);
    bool step_forward();
    bool step_backward();
    void seek(EventPosition target);
    void seek_sequence(Sequence id);
    void seek_time(Tick target);
    void beginning() { seek(EventPosition{}); }
    void latest() { seek(history().end()); }
    void run_until(EventPosition target);
    void run_until_time(Tick target, std::size_t budget = 1'000'000);
    void run(std::size_t budget = 1'000'000);
    BranchId branch(std::string name, BranchEdit change);
    void select_branch(BranchId id);

private:
    struct Branch {
        BranchMetadata info;
        ExecutionHistory history;
        std::map<EventPosition, SnapshotId> nearest;
        std::vector<SnapshotId> checkpoints;
        std::map<EventPosition, std::vector<BranchEdit>> edits;
        std::optional<EventPosition> completion;
    };
    static void apply(ProcessManager& os, const BranchEdit& edit);
    static void replay_one(ProcessManager& os, const Branch& branch);
    [[nodiscard]] std::unique_ptr<ProcessManager> recover(const Branch& branch, EventPosition target) const;
    SnapshotId save(Branch& branch, const ProcessManager& os, CheckpointKind kind);

    SnapshotManager snapshots_;
    std::size_t interval_;
    std::unique_ptr<ProcessManager> live_;
    BranchId active_{1};
    std::map<BranchId, Branch> branches_;
};
} // namespace kernelx
