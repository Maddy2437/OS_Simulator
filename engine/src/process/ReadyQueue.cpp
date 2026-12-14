#include "process/ReadyQueue.hpp"
#include <algorithm>
#include <stdexcept>

namespace kernelx {
void ReadyQueue::enqueue(ProcessId pid) {
    if (number(pid) <= 0) throw std::invalid_argument("invalid PID");
    if (contains(pid)) throw std::logic_error("process already ready");
    ids_.push_back(pid);
}

std::optional<ProcessId> ReadyQueue::dequeue() {
    if (empty()) return std::nullopt;
    const auto pid = ids_.front();
    ids_.pop_front();
    return pid;
}

bool ReadyQueue::remove(ProcessId pid) {
    auto it = std::ranges::find(ids_, pid);
    if (it == ids_.end()) return false;
    ids_.erase(it);
    return true;
}

bool ReadyQueue::contains(ProcessId pid) const {
    return std::ranges::find(ids_, pid) != ids_.end();
}
} // namespace kernelx
