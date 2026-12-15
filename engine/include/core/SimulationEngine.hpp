#pragma once
#include "core/SimulationState.hpp"
#include "events/EventDispatcher.hpp"
#include "events/EventLogger.hpp"
#include "events/EventQueue.hpp"

namespace kernelx {
// Single-threaded. Handlers may schedule events and request a pause, never re-enter execution.
class SimulationEngine {
public:
    SimulationEngine() = default;
    // Callbacks may capture this instance by reference. Keep its address stable.
    SimulationEngine(const SimulationEngine&) = delete;
    SimulationEngine& operator=(const SimulationEngine&) = delete;

    void initialize();
    Sequence schedule(Tick timestamp, Payload payload);
    [[nodiscard]] bool cancel(Sequence id);
    [[nodiscard]] std::optional<SimulationEvent> step();
    std::size_t run();
    std::size_t run_for(std::size_t event_limit);
    void pause();
    std::size_t resume();
    void reset();

    [[nodiscard]] SimulationStatus status() const noexcept { return status_; }
    [[nodiscard]] Tick now() const noexcept { return clock_.now(); }
    [[nodiscard]] std::size_t pending() const noexcept { return queue_.size(); }
    [[nodiscard]] std::optional<SimulationEvent> pending_event(Sequence id) const {
        return queue_.find(id);
    }
    [[nodiscard]] std::optional<Tick> next_time() const noexcept {
        if (const auto* next = queue_.peek()) return next->timestamp();
        return {};
    }
    [[nodiscard]] SimulationState state() const noexcept {
        return {status_, now(), pending(), log_.size()};
    }
    [[nodiscard]] EventDispatcher& dispatcher() noexcept { return dispatcher_; }
    [[nodiscard]] const EventLogger& log() const noexcept { return log_; }
    [[nodiscard]] const std::vector<SimulationEvent>& history() const noexcept {
        return log_.events();
    }

private:
    friend class StateCodec;
    void execute_next();

    SimulationClock clock_;
    EventQueue queue_;
    EventDispatcher dispatcher_;
    EventLogger log_;
    SimulationStatus status_ = SimulationStatus::Created;
    bool pause_requested_ = false;
};
} // namespace kernelx
