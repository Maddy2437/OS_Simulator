#include "events/ProcessEvents.hpp"

namespace kernelx {
std::string_view to_string(ProcessKind kind) noexcept {
    using enum ProcessKind;
    switch (kind) {
    case ProcessCreated: return "ProcessCreated";
    case ProcessAdmitted: return "ProcessAdmitted";
    case ProcessDispatched: return "ProcessDispatched";
    case ProcessPreempted: return "ProcessPreempted";
    case ProcessBlocked: return "ProcessBlocked";
    case ProcessUnblocked: return "ProcessUnblocked";
    case ProcessTerminated: return "ProcessTerminated";
    case ContextSwitchStarted: return "ContextSwitchStarted";
    case ContextSwitchCancelled: return "ContextSwitchCancelled";
    case ProcessForked: return "ProcessForked";
    case ProgramReplaced: return "ProgramReplaced";
    case ChildWait: return "ChildWait";
    }
    return "Unknown";
}
} // namespace kernelx
