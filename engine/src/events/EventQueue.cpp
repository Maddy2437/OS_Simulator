#include "events/EventQueue.hpp"
#include <limits>
#include <stdexcept>
#include <utility>

namespace kernelx {
bool EventQueue::Later::operator()(const SimulationEvent& a, const SimulationEvent& b) const noexcept {
    return std::pair{a.timestamp(), a.sequence()} > std::pair{b.timestamp(), b.sequence()};
}

Sequence EventQueue::schedule(Tick timestamp, Payload payload) {
    if (last_ == std::numeric_limits<Sequence>::max()) {
        throw std::overflow_error("event sequence exhausted");
    }
    // Only successful insertions consume identifiers.
    events_.emplace(timestamp, last_ + 1, payload);
    return ++last_;
}

const SimulationEvent* EventQueue::peek() const noexcept {
    return empty() ? nullptr : &events_.top();
}

std::optional<SimulationEvent> EventQueue::pop() {
    if (empty()) return std::nullopt;
    auto event = events_.top();
    events_.pop();
    return event;
}

void EventQueue::reset() {
    events_ = {};
    last_ = 0;
}
} // namespace kernelx
