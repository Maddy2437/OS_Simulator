#include "debugger/DebuggerController.hpp"
#include <stdexcept>
#include <type_traits>

namespace kernelx {
Timeline DebuggerController::timeline() const {
    const auto& b = branches_.at(active_);
    Timeline result{b.info, position(), b.completion, {}, {}, {}};
    result.points.push_back({{}, 0, 0, b.info.id});
    for (const auto& entry : b.history.entries()) {
        result.points.push_back({entry.position, entry.event.timestamp(), entry.event.sequence(), entry.origin});
    }
    for (const auto id : b.checkpoints) result.checkpoints.push_back(snapshots_.get(id).metadata);
    for (const auto& [at, commands] : b.edits) result.edits.push_back(at);
    return result;
}

std::vector<BranchMetadata> DebuggerController::branches() const {
    std::vector<BranchMetadata> result;
    for (const auto& [id, branch] : branches_) result.push_back(branch.info);
    return result;
}

void DebuggerController::apply(ProcessManager& os, const BranchEdit& edit) {
    std::visit([&](const auto& op) {
        using T = std::decay_t<decltype(op)>;
        if constexpr (std::is_same_v<T, AddJob>) os.create(op.program, op.arrival);
        else if constexpr (std::is_same_v<T, TerminateJob>) os.terminate(op.pid);
        else if constexpr (std::is_same_v<T, ProtectPage>) os.memory().protect(op.pid, op.page, op.permissions);
        else {
            if (os.memory().config().replacement == ReplacementAlgorithm::Optimal) {
                throw std::invalid_argument("cannot extend a fixed Optimal trace");
            }
            os.memory().schedule_access(op.at, op.pid, op.address, op.type);
        }
    }, edit);
}

BranchId DebuggerController::branch(std::string name, BranchEdit change) {
    if (name.empty()) throw std::invalid_argument("empty branch name");
    for (const auto& [id, b] : branches_) {
        if (b.info.name == name) throw std::invalid_argument("duplicate branch name");
    }
    auto candidate = StateCodec::restore(StateCodec::capture(*live_));
    apply(*candidate, change);
    const auto at = position();
    const auto& parent = branches_.at(active_);
    const BranchId id{branches_.size() + 1};
    Branch child{};
    child.info = {id, std::move(name), active_, at};
    const auto& rows = parent.history.entries();
    child.history.entries_.assign(rows.begin(), rows.begin() + static_cast<std::ptrdiff_t>(count(at)));
    // The edited boundary supersedes the parent checkpoint at exactly this position.
    child.nearest.insert(parent.nearest.begin(), parent.nearest.lower_bound(at));
    for (auto checkpoint : parent.checkpoints) {
        if (snapshots_.get(checkpoint).metadata.position < at) child.checkpoints.push_back(checkpoint);
    }
    child.edits.insert(parent.edits.begin(), parent.edits.upper_bound(at));
    child.edits[at].push_back(std::move(change));
    save(child, *candidate, CheckpointKind::Branch);
    branches_.emplace(id, std::move(child));
    live_ = std::move(candidate);
    active_ = id;
    return id;
}

void DebuggerController::select_branch(BranchId id) {
    const auto& b = branches_.at(id);
    live_ = recover(b, b.history.end());
    active_ = id;
}
} // namespace kernelx
