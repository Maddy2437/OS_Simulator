#pragma once
#include "events/SimulationEvent.hpp"
#include <optional>
#include <vector>

namespace kernelx {
class EventQueue {
public:
    Sequence schedule(Tick timestamp, Payload payload);
    [[nodiscard]] const SimulationEvent* peek() const noexcept;
    [[nodiscard]] std::optional<SimulationEvent> pop();
    [[nodiscard]] bool empty() const noexcept { return events_.empty(); }
    [[nodiscard]] std::size_t size() const noexcept { return events_.size(); }
    [[nodiscard]] std::optional<SimulationEvent> find(Sequence id) const;
    [[nodiscard]] bool cancel(Sequence id);
    void reset();

private:
    friend class StateCodec;
    struct Later {
        bool operator()(const SimulationEvent& a, const SimulationEvent& b) const noexcept;
    };
    std::vector<SimulationEvent> events_;
    Sequence last_ = 0;
};
} // namespace kernelx
