#pragma once
#include "process/ProcessId.hpp"
#include <optional>
#include <string_view>

namespace kernelx {
// Facts share an envelope. Commands that drive the CPU have their own dispatcher slots.
enum class ProcessKind {
    ProcessCreated, ProcessAdmitted, ProcessDispatched, ProcessPreempted,
    ProcessBlocked, ProcessUnblocked, ProcessTerminated, ContextSwitchStarted,
    ContextSwitchCancelled, ProcessForked, ProgramReplaced, ChildWait
};

[[nodiscard]] std::string_view to_string(ProcessKind kind) noexcept;

struct ProcessEvent {
    ProcessId pid{};
    ProcessKind kind{};
    std::optional<ProcessId> related{};
    bool operator==(const ProcessEvent&) const = default;
};

struct ContextSwitchCompleted {
    ProcessId pid{};
    bool operator==(const ContextSwitchCompleted&) const = default;
};
struct CpuDispatch {
    ProcessId pid{};
    bool operator==(const CpuDispatch&) const = default;
};
struct CpuSliceEnded {
    ProcessId pid{};
    bool operator==(const CpuSliceEnded&) const = default;
};
} // namespace kernelx
