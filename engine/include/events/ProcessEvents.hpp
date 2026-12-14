#pragma once
#include "events/MemoryEvents.hpp"
#include <optional>
#include <string_view>

namespace kernelx {
// Facts share an envelope. Commands that drive the CPU have their own dispatcher slots.
enum class ProcessKind : std::uint8_t {
    ProcessCreated, ProcessAdmitted, ProcessDispatched, ProcessPreempted,
    ProcessBlocked, ProcessUnblocked, ProcessTerminated, ContextSwitchStarted,
    ContextSwitchCancelled, ProcessForked, ProgramReplaced, ChildWait
};

[[nodiscard]] std::string_view to_string(ProcessKind kind) noexcept;

struct ProcessEvent {
    ProcessId pid{};
    ProcessKind kind{};
    // Creation and termination commit both lifecycle changes in one notification.
    std::optional<MemoryKind> space_change{};
    ProcessEvent() = default;
    ProcessEvent(ProcessId id, ProcessKind type, std::optional<ProcessId> other = {},
                 std::optional<MemoryKind> change = {})
        : pid(id), kind(type), space_change(change), related_(other.value_or(ProcessId{})) {}
    [[nodiscard]] std::optional<ProcessId> related() const noexcept {
        if (related_ == ProcessId{}) return std::nullopt;
        return related_;
    }
    bool operator==(const ProcessEvent&) const = default;

private:
    // PIDs start at one. Encode absence as zero inside this payload only.
    ProcessId related_{};
};

struct ContextSwitchCompleted {
    ProcessId pid{};
    bool operator==(const ContextSwitchCompleted&) const = default;
};
struct CpuDispatch {
    ProcessId pid{};
    bool operator==(const CpuDispatch&) const = default;
};
struct SchedulingPoint {
    bool operator==(const SchedulingPoint&) const = default;
};
struct QuantumExpired {
    ProcessId pid{};
    bool operator==(const QuantumExpired&) const = default;
};
struct CpuSliceEnded {
    ProcessId pid{};
    bool operator==(const CpuSliceEnded&) const = default;
};
} // namespace kernelx
