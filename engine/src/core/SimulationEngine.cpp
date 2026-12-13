#include "core/SimulationEngine.hpp"
#include <stdexcept>

namespace kernelx {
Sequence SimulationEngine::schedule(Tick timestamp, Payload payload) {
    if (timestamp < now()) throw std::invalid_argument("cannot schedule in the past");
    return queue_.schedule(timestamp, payload);
}

std::optional<SimulationEvent> SimulationEngine::step() {
    const auto* event = queue_.peek();
    if (!event) return std::nullopt;
    // Allocate history before mutating time or removing the pending event.
    history_.push_back(*event);
    clock_.advance_to(event->timestamp());
    return queue_.pop();
}

std::size_t SimulationEngine::run() {
    const auto start = history_.size();
    while (step().has_value()) {}
    return history_.size() - start;
}

void SimulationEngine::reset() {
    queue_.reset();
    clock_.reset();
    history_.clear();
}
} // namespace kernelx
