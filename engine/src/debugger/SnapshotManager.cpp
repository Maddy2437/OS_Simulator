#include "debugger/SnapshotManager.hpp"
#include <limits>
#include <stdexcept>

namespace kernelx {
SnapshotManager::SnapshotManager(std::string scenario) : scenario_(std::move(scenario)) {
    if (scenario_.empty()) throw std::invalid_argument("missing scenario name");
}

SnapshotId SnapshotManager::create(const ProcessManager& os) {
    return save(os, BranchId{1}, CheckpointKind::Manual, nullptr);
}

SnapshotId SnapshotManager::save(const ProcessManager& os, BranchId branch, CheckpointKind kind,
                                 const SimulationSnapshot* prefix) {
    if (saved_.size() == std::numeric_limits<std::uint64_t>::max()) throw std::overflow_error("snapshot ID");
    const SnapshotId id{saved_.size() + 1};
    auto state = StateCodec::encode(os, prefix);
    const auto& k = state.kernel;
    const auto size = state.new_bytes() + sizeof(SnapshotMetadata) + scenario_.size();
    SnapshotMetadata metadata{id, branch, EventPosition{k.events.size()},
        k.events.size() ? k.events.at(k.events.size() - 1).sequence() : 0, k.state.now, k.state.status,
        kind, scenario_, state.schema, size};
    saved_.emplace(id, Snapshot{std::move(metadata), std::move(state)});
    bytes_ += size;
    return id;
}

std::vector<SnapshotMetadata> SnapshotManager::list() const {
    std::vector<SnapshotMetadata> result;
    result.reserve(saved_.size());
    for (const auto& [id, snapshot] : saved_) result.push_back(snapshot.metadata);
    return result;
}
} // namespace kernelx
