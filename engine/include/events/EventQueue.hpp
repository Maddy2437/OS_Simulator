#pragma once
#include "events/SimulationEvent.hpp"
#include <optional>
#include <queue>
#include <vector>

namespace kernelx {
class EventQueue {
public:
    Sequence schedule(Tick timestamp, Payload payload);
    [[nodiscard]] const SimulationEvent* peek() const noexcept;
    [[nodiscard]] std::optional<SimulationEvent> pop();
    [[nodiscard]] bool empty() const noexcept { return events_.empty(); }
    [[nodiscard]] std::size_t size() const noexcept { return events_.size(); }
    void reset();

private:
    struct Later {
        bool operator()(const SimulationEvent& a, const SimulationEvent& b) const noexcept;
    };
    std::priority_queue<SimulationEvent, std::vector<SimulationEvent>, Later> events_;
    Sequence last_ = 0;
};
} // namespace kernelx
