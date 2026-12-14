#include "core/SimulationEngine.hpp"
#include <limits>
#include <stdexcept>

namespace kernelx {
std::string_view to_string(SimulationStatus status) noexcept {
    switch (status) {
    case SimulationStatus::Created: return "Created";
    case SimulationStatus::Ready: return "Ready";
    case SimulationStatus::Running: return "Running";
    case SimulationStatus::Paused: return "Paused";
    case SimulationStatus::Completed: return "Completed";
    case SimulationStatus::Failed: return "Failed";
    }
    return "Unknown";
}

void SimulationEngine::initialize() {
    if (status_ != SimulationStatus::Created) {
        throw std::logic_error("initialize requires a newly created or reset engine");
    }
    status_ = SimulationStatus::Ready;
}

Sequence SimulationEngine::schedule(Tick timestamp, Payload payload) {
    if (status_ == SimulationStatus::Failed) throw std::logic_error("reset the failed engine");
    if (timestamp < now()) throw std::invalid_argument("cannot schedule in the past");
    const auto id = queue_.schedule(timestamp, payload);
    if (status_ == SimulationStatus::Created || status_ == SimulationStatus::Completed) {
        status_ = SimulationStatus::Ready;
    }
    return id;
}

bool SimulationEngine::cancel(Sequence id) {
    if (status_ == SimulationStatus::Failed) throw std::logic_error("reset the failed engine");
    if (!queue_.cancel(id)) return false;
    if (queue_.empty() && status_ != SimulationStatus::Running) {
        status_ = SimulationStatus::Completed;
    }
    return true;
}

void SimulationEngine::execute_next() {
    // Reserve the record before consuming work. Never hold a heap reference across dispatch.
    log_.begin(*queue_.peek());
    const auto event = queue_.pop().value();
    clock_.advance_to(event.timestamp());
    try {
        const bool handled = dispatcher_.dispatch(event);
        log_.finish(handled ? EventOutcome::Handled : EventOutcome::Unhandled);
    } catch (...) {
        log_.finish(EventOutcome::Failed);
        throw;
    }
}

std::optional<SimulationEvent> SimulationEngine::step() {
    if (run_for(1) == 0) return std::nullopt;
    return history().back();
}

std::size_t SimulationEngine::run() {
    return run_for(std::numeric_limits<std::size_t>::max());
}

std::size_t SimulationEngine::run_for(std::size_t event_limit) {
    if (event_limit == 0) throw std::invalid_argument("event limit must be positive");
    if (status_ == SimulationStatus::Running) throw std::logic_error("nested execution");
    if (status_ == SimulationStatus::Failed) throw std::logic_error("reset the failed engine");
    if (status_ == SimulationStatus::Completed) return 0;
    if (status_ == SimulationStatus::Created) initialize();

    status_ = SimulationStatus::Running;
    pause_requested_ = false;
    std::size_t count = 0;
    try {
        while (count < event_limit && !pause_requested_ && !queue_.empty()) {
            execute_next();
            ++count;
        }
    } catch (...) {
        status_ = SimulationStatus::Failed;
        throw;
    }
    status_ = queue_.empty() ? SimulationStatus::Completed : SimulationStatus::Paused;
    return count;
}

void SimulationEngine::pause() {
    if (status_ != SimulationStatus::Running) throw std::logic_error("pause requires execution");
    pause_requested_ = true;
}

std::size_t SimulationEngine::resume() {
    if (status_ != SimulationStatus::Paused) throw std::logic_error("resume requires paused state");
    return run();
}

void SimulationEngine::reset() {
    if (status_ == SimulationStatus::Running) throw std::logic_error("cannot reset during dispatch");
    queue_.reset();
    clock_.reset();
    log_.clear();
    pause_requested_ = false;
    status_ = SimulationStatus::Created;
}
} // namespace kernelx
