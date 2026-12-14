#include "events/EventLogger.hpp"

namespace kernelx {
std::string_view to_string(EventOutcome outcome) noexcept {
    switch (outcome) {
    case EventOutcome::Executing: return "Executing";
    case EventOutcome::Handled: return "Handled";
    case EventOutcome::Unhandled: return "Unhandled";
    case EventOutcome::Failed: return "Failed";
    }
    return "Unknown";
}

EventRecord EventLogger::at(std::size_t index) const {
    return {index + 1, events_.at(index), outcomes_.at(index)};
}

void EventLogger::begin(const SimulationEvent& event) {
    events_.push_back(event);
    try {
        outcomes_.push_back(EventOutcome::Executing);
    } catch (...) {
        events_.pop_back();
        throw;
    }
}

void EventLogger::clear() noexcept {
    events_.clear();
    outcomes_.clear();
}
} // namespace kernelx
