#include "events/SimulationEvent.hpp"
#include <stdexcept>

namespace kernelx {
SimulationEvent::SimulationEvent(Tick timestamp, Sequence sequence, Payload payload)
    : timestamp_(timestamp), sequence_(sequence), payload_(payload) {
    if (timestamp < 0) throw std::invalid_argument("negative event timestamp");
    if (sequence == 0) throw std::invalid_argument("sequence zero is reserved");
    if (auto* arrival = std::get_if<ProcessArrival>(&payload); arrival && arrival->pid <= 0) {
        throw std::invalid_argument("process ID must be positive");
    }
}
} // namespace kernelx
