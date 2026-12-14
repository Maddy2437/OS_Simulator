#pragma once
#include "process/ProcessId.hpp"
#include <deque>
#include <optional>

namespace kernelx {
class ReadyQueue {
public:
    void enqueue(ProcessId pid);
    [[nodiscard]] std::optional<ProcessId> dequeue();
    [[nodiscard]] bool remove(ProcessId pid);
    [[nodiscard]] bool contains(ProcessId pid) const;
    [[nodiscard]] const auto& entries() const noexcept { return ids_; }
    [[nodiscard]] bool empty() const noexcept { return ids_.empty(); }
    [[nodiscard]] std::size_t size() const noexcept { return ids_.size(); }
    void clear() noexcept { ids_.clear(); }
private:
    std::deque<ProcessId> ids_;
};
} // namespace kernelx
