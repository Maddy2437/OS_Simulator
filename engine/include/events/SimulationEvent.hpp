#pragma once
#include "core/SimulationClock.hpp"
#include "events/ProcessEvents.hpp"
#include <variant>

namespace kernelx {
using Sequence = std::uint64_t;

struct ProcessArrival {
    int pid{};
    bool operator==(const ProcessArrival&) const = default;
};
struct TimerInterrupt {
    bool operator==(const TimerInterrupt&) const = default;
};
struct IoRequest {
    int pid{};
    bool operator==(const IoRequest&) const = default;
};
struct IoCompleted {
    int pid{};
    bool operator==(const IoCompleted&) const = default;
};
using Payload = std::variant<ProcessArrival, TimerInterrupt, IoRequest, IoCompleted,
                             ProcessEvent, ContextSwitchCompleted, CpuDispatch, CpuSliceEnded,
                             SchedulingPoint, QuantumExpired, MemoryEvent>;

[[nodiscard]] inline std::optional<MemoryKind> memory_kind(const Payload& payload) noexcept {
    if (const auto* e = std::get_if<MemoryEvent>(&payload)) return e->kind;
    if (const auto* e = std::get_if<ProcessEvent>(&payload)) return e->space_change;
    return {};
}

class SimulationEvent {
public:
    SimulationEvent(Tick timestamp, Sequence sequence, Payload payload);
    [[nodiscard]] Tick timestamp() const noexcept { return timestamp_; }
    [[nodiscard]] Sequence sequence() const noexcept { return sequence_; }
    [[nodiscard]] const Payload& payload() const noexcept { return payload_; }
    bool operator==(const SimulationEvent&) const = default;

private:
    Tick timestamp_;
    Sequence sequence_;
    Payload payload_;
};
} // namespace kernelx
