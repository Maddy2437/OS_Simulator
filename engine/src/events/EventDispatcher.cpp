#include "events/EventDispatcher.hpp"

namespace kernelx {
bool EventDispatcher::dispatch(const SimulationEvent& event) const {
    // Keep the active callable alive even if it unregisters itself.
    const auto handler = handlers_.at(event.payload().index());
    if (!handler) return false;
    (*handler)(event);
    return true;
}
} // namespace kernelx
