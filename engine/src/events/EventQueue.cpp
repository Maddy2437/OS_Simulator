#include "events/EventQueue.hpp"
#include <algorithm>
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
    events_.emplace_back(timestamp, last_ + 1, payload);
    std::push_heap(events_.begin(), events_.end(), Later{});
    return ++last_;
}

const SimulationEvent* EventQueue::peek() const noexcept {
    return empty() ? nullptr : &events_.front();
}

std::optional<SimulationEvent> EventQueue::pop() {
    if (empty()) return std::nullopt;
    std::pop_heap(events_.begin(), events_.end(), Later{});
    auto event = events_.back();
    events_.pop_back();
    return event;
}

std::optional<SimulationEvent> EventQueue::find(Sequence id) const {
    const auto it = std::ranges::find(events_, id, &SimulationEvent::sequence);
    if (it == events_.end()) return {};
    return *it;
}

bool EventQueue::cancel(Sequence id) {
    auto it = std::ranges::find(events_, id, &SimulationEvent::sequence);
    if (it == events_.end()) return false;
    *it = events_.back();
    events_.pop_back();
    std::make_heap(events_.begin(), events_.end(), Later{});
    return true;
}

void EventQueue::reset() {
    events_ = {};
    last_ = 0;
}
} // namespace kernelx
