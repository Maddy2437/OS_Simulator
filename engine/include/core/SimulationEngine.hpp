#pragma once
#include "events/EventQueue.hpp"

namespace kernelx {
class SimulationEngine {
public:
    Sequence schedule(Tick timestamp, Payload payload);
    [[nodiscard]] std::optional<SimulationEvent> step();
    std::size_t run();
    void reset();

    [[nodiscard]] Tick now() const noexcept { return clock_.now(); }
    [[nodiscard]] std::size_t pending() const noexcept { return queue_.size(); }
    [[nodiscard]] const std::vector<SimulationEvent>& history() const noexcept { return history_; }

private:
    SimulationClock clock_;
    EventQueue queue_;
    std::vector<SimulationEvent> history_;
};
} // namespace kernelx
