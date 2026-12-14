#pragma once
#include "events/SimulationEvent.hpp"
#include <cstddef>
#include <string_view>
#include <vector>

namespace kernelx {
enum class EventOutcome { Executing, Handled, Unhandled, Failed };
[[nodiscard]] std::string_view to_string(EventOutcome outcome) noexcept;

struct EventRecord {
    std::size_t order;
    SimulationEvent event;
    EventOutcome outcome;
    bool operator==(const EventRecord&) const = default;
};

class EventLogger {
public:
    [[nodiscard]] std::size_t size() const noexcept { return events_.size(); }
    [[nodiscard]] EventRecord at(std::size_t index) const;
    [[nodiscard]] const std::vector<SimulationEvent>& events() const noexcept { return events_; }

private:
    friend class StateCodec;
    friend class SimulationEngine;
    void begin(const SimulationEvent& event);
    void finish(EventOutcome outcome) noexcept { outcomes_.back() = outcome; }
    void clear() noexcept;

    // Parallel outcomes preserve the Day 1 history API without duplicating payloads.
    std::vector<SimulationEvent> events_;
    std::vector<EventOutcome> outcomes_;
};
} // namespace kernelx
