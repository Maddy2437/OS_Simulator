#include "events/MemoryEvents.hpp"

namespace kernelx {
std::string_view to_string(MemoryKind kind) {
    using enum MemoryKind;
    switch (kind) {
    case AddressSpaceCreated: return "AddressSpaceCreated";
    case AddressSpaceDestroyed: return "AddressSpaceDestroyed";
    case PageAllocated: return "PageAllocated";
    case PageFreed: return "PageFreed";
    case PageMapped: return "PageMapped";
    case PageUnmapped: return "PageUnmapped";
    case PermissionsChanged: return "PermissionsChanged";
    case MemoryAccess: return "MemoryAccess";
    case PageFault: return "PageFault";
    case PermissionViolation: return "PermissionViolation";
    }
    return "Unknown";
}
} // namespace kernelx
