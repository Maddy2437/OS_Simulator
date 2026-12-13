#include "core/SimulationClock.hpp"
#include <limits>
#include <stdexcept>

namespace kernelx {
void SimulationClock::advance_to(Tick target) {
    if (target < time_) throw std::invalid_argument("cannot move virtual time backward");
    time_ = target;
}

void SimulationClock::advance_by(Tick delta) {
    if (delta < 0) throw std::invalid_argument("negative time increment");
    if (delta > std::numeric_limits<Tick>::max() - time_) {
        throw std::overflow_error("virtual clock overflow");
    }
    time_ += delta;
}
} // namespace kernelx
