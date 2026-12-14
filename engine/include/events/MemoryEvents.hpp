#pragma once
#include "process/ProcessId.hpp"
#include <cstdint>
#include <string_view>

namespace kernelx {
enum class MemoryKind : std::uint8_t {
    AddressSpaceCreated, AddressSpaceDestroyed, PageAllocated, PageFreed, PageMapped,
    PageUnmapped, PermissionsChanged, MemoryAccess, PageFault, PermissionViolation,
    TlbHit, TlbMiss, TlbEntryInserted, TlbEntryEvicted, TlbInvalidated,
    PageReference, PageLoaded, PageEvicted, PageReplacement, DirtyPageWriteBack, AccessRequested
};
[[nodiscard]] std::string_view to_string(MemoryKind kind);

// The immutable detail lives in the owning run. Avoid putting a full translation in every heap slot.
struct MemoryEvent {
    ProcessId subject{};
    std::uint32_t detail{};
    MemoryKind kind{};
    bool operator==(const MemoryEvent&) const = default;
};
} // namespace kernelx
