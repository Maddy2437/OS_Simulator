#include "debugger/DebuggerController.hpp"
#include <limits>
#include <stdexcept>

namespace kernelx {
DebuggerController::DebuggerController(const ProcessManager& scenario, std::string name, std::size_t interval)
    : snapshots_(std::move(name)), interval_(interval) {
    if (!interval) throw std::invalid_argument("checkpoint interval must be positive");
    if (!scenario.kernel().history().empty()) throw std::invalid_argument("start before the first event");
    Branch root{};
    root.info = {active_, "main", {}, {}};
    const auto id = save(root, scenario, CheckpointKind::Initial);
    live_ = StateCodec::restore(snapshots_.get(id).state);
    if (live_->kernel().status() == SimulationStatus::Completed) root.completion = position();
    branches_.emplace(active_, std::move(root));
}

SnapshotId DebuggerController::save(Branch& branch, const ProcessManager& os, CheckpointKind kind) {
    const EventPosition at{os.kernel().history().size()};
    const auto next = branch.nearest.upper_bound(at);
    const auto* prefix = next == branch.nearest.begin() ? nullptr : &snapshots_.get(std::prev(next)->second).state;
    const auto id = snapshots_.save(os, branch.info.id, kind, prefix);
    branch.nearest[at] = id;
    branch.checkpoints.push_back(id);
    return id;
}

SnapshotId DebuggerController::checkpoint() {
    return save(branches_.at(active_), *live_, CheckpointKind::Manual);
}

void DebuggerController::restore(SnapshotId id) {
    const auto& saved = snapshots_.get(id);
    live_ = StateCodec::restore(saved.state);
    active_ = saved.metadata.branch;
}

void DebuggerController::replay_one(ProcessManager& os, const Branch& branch) {
    const EventPosition next{os.kernel().history().size() + 1};
    EventReplayer::replay(os, branch.history.at(next));
    if (auto it = branch.edits.find(next); it != branch.edits.end()) {
        for (const auto& command : it->second) apply(os, command);
    }
}

std::unique_ptr<ProcessManager> DebuggerController::recover(const Branch& branch, EventPosition target) const {
    if (target > branch.history.end()) throw std::out_of_range("event position beyond recorded history");
    const auto id = std::prev(branch.nearest.upper_bound(target))->second;
    const auto& saved = snapshots_.get(id);
    auto candidate = StateCodec::restore(saved.state);
    while (candidate->kernel().history().size() < count(target)) replay_one(*candidate, branch);
    return candidate;
}

bool DebuggerController::step_forward() {
    auto& branch = branches_.at(active_);
    const auto before = position();
    if (before == branch.history.end() && !live_->kernel().pending()) return false;
    try {
        if (before < branch.history.end()) {
            replay_one(*live_, branch);
            return true;
        }
        branch.history.entries_.push_back(EventReplayer::execute(*live_, active_));
    } catch (...) {
        // A failed command or diverging replay cannot leave a half-applied live cursor.
        live_ = recover(branch, before);
        throw;
    }
    if (live_->kernel().status() == SimulationStatus::Completed) branch.completion = position();
    if (count(position()) % interval_ == 0) save(branch, *live_, CheckpointKind::Automatic);
    return true;
}

bool DebuggerController::step_backward() {
    if (!count(position())) return false;
    seek(EventPosition{count(position()) - 1});
    return true;
}

void DebuggerController::seek(EventPosition target) {
    if (target != position()) live_ = recover(branches_.at(active_), target);
}

void DebuggerController::seek_sequence(Sequence id) { seek(history().by_sequence(id)); }
void DebuggerController::seek_time(Tick target) { seek(history().through(target)); }

void DebuggerController::run_until(EventPosition target) {
    if (target < position()) throw std::invalid_argument("run_until is forward only");
    while (position() < target) {
        if (!step_forward()) throw std::out_of_range("simulation completed before target");
    }
}

void DebuggerController::run_until_time(Tick target, std::size_t budget) {
    if (target < live_->kernel().now()) throw std::invalid_argument("time is in the past");
    while (const auto next = live_->kernel().next_time()) {
        if (*next > target) return;
        if (!budget) throw std::length_error("debugger event budget exhausted");
        --budget;
        if (!step_forward()) return;
    }
}

void DebuggerController::run(std::size_t budget) {
    run_until_time(std::numeric_limits<Tick>::max(), budget);
}

StateDiff DebuggerController::compare(SnapshotId a, SnapshotId b) const {
    return compare_states(snapshots_.get(a).state, snapshots_.get(b).state);
}
} // namespace kernelx
