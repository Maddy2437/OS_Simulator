#pragma once
#include "debugger/SimulationSnapshot.hpp"

namespace kernelx {
enum class SnapshotId : std::uint64_t {};
enum class BranchId : std::uint64_t {};
enum class EventPosition : std::size_t {}; // Number executed. Zero is the initial boundary.
constexpr std::size_t count(EventPosition position) { return static_cast<std::size_t>(position); }

enum class CheckpointKind { Initial, Automatic, Manual, Branch };

struct SnapshotMetadata {
    SnapshotId id;
    BranchId branch;
    EventPosition position;
    Sequence last_executed;
    Tick time;
    SimulationStatus status;
    CheckpointKind kind;
    std::string scenario;
    unsigned schema;
    std::size_t bytes;
    // IDs increase in creation order across all branches of a session.
    bool operator==(const SnapshotMetadata&) const = default;
};

struct Snapshot {
    SnapshotMetadata metadata;
    SimulationSnapshot state;
};

class SnapshotManager {
public:
    explicit SnapshotManager(std::string scenario);
    SnapshotId create(const ProcessManager& os);
    [[nodiscard]] const Snapshot& get(SnapshotId id) const { return saved_.at(id); }
    [[nodiscard]] std::vector<SnapshotMetadata> list() const;
    [[nodiscard]] std::size_t bytes() const noexcept { return bytes_; }

private:
    friend class DebuggerController;
    SnapshotId save(const ProcessManager& os, BranchId branch, CheckpointKind kind,
                    const SimulationSnapshot* prefix);
    std::string scenario_;
    std::map<SnapshotId, Snapshot> saved_;
    std::size_t bytes_ = 0;
};
} // namespace kernelx
