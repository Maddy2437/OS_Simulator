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
    case TlbHit: return "TlbHit";
    case TlbMiss: return "TlbMiss";
    case TlbEntryInserted: return "TlbEntryInserted";
    case TlbEntryEvicted: return "TlbEntryEvicted";
    case TlbInvalidated: return "TlbInvalidated";
    case PageReference: return "PageReference";
    case PageLoaded: return "PageLoaded";
    case PageEvicted: return "PageEvicted";
    case PageReplacement: return "PageReplacement";
    case AccessRequested: return "AccessRequested";
    case DirtyPageWriteBack: return "DirtyPageWriteBack";
    }
    return "Unknown";
}
} // namespace kernelx
