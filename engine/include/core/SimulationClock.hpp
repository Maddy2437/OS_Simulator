#pragma once
#include <cstdint>

namespace kernelx {
using Tick = std::int64_t;

class SimulationClock {
public:
    [[nodiscard]] Tick now() const noexcept { return time_; }
    void advance_to(Tick target);
    void advance_by(Tick delta);
    void reset() noexcept { time_ = 0; }

private:
    Tick time_ = 0;
};
} // namespace kernelx
