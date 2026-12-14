#pragma once
#include "core/SimulationClock.hpp"
#include <cstddef>
#include <string_view>

namespace kernelx {
enum class SimulationStatus { Created, Ready, Running, Paused, Completed, Failed };

[[nodiscard]] std::string_view to_string(SimulationStatus status) noexcept;

// A value snapshot of the public counters. The queue and clock remain authoritative.
struct SimulationState {
    SimulationStatus status;
    Tick now;
    std::size_t pending;
    std::size_t attempts;
    bool operator==(const SimulationState&) const = default;
};
} // namespace kernelx
