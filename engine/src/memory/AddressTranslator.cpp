#include "memory/AddressTranslator.hpp"
#include <stdexcept>

namespace kernelx {
namespace {
bool allowed(Permissions permissions, AccessType type) {
    switch (type) {
    case AccessType::Read: return permissions.read;
    case AccessType::Write: return permissions.write;
    case AccessType::Execute: return permissions.execute;
    }
    throw std::invalid_argument("unknown memory access type");
}
} // namespace

TranslationResult AddressTranslator::translate(AddressSpaces& spaces, const PhysicalMemory& ram,
        ProcessId pid, VirtualAddress address, AccessType type, Tick now, TranslationPath* path) {
    using enum TranslationStatus;
    const auto raw = static_cast<std::uint64_t>(address);
    const VirtualPage vpn{raw / ram.page_size()};
    TranslationResult result{pid, address, vpn, raw % ram.page_size(), type, now, InvalidSpace};
    // The split is diagnostic even on failure. Never index the table before checking the byte limit.
    const auto space = spaces.find(pid);
    if (space == spaces.end()) return result;
    if (!space->second.valid(address)) {
        result.status = InvalidAddress;
        return result;
    }
    PageTableEntry* entry = nullptr;
    Permissions permissions;
    if (path && path->cache && path->cache->capacity()) {
        const auto line = path->cache->lookup({pid, vpn});
        path->outcome = line ? TlbOutcome::Hit : TlbOutcome::Miss;
        if (line) {
            result.frame = line->entry.frame;
            permissions = line->entry.permissions;
            entry = &line->metadata.get();
        }
    }
    if (!entry) {
        auto& entries = space->second.table_.entries_;
        const auto found = entries.find(vpn);
        if (found == entries.end()) {
            result.status = Unmapped;
            return result;
        }
        entry = &found->second;
        permissions = entry->permissions;
        if (!entry->present()) {
            // A disallowed request must never trigger a load or displace a resident.
            result.status = path && path->demand && !allowed(permissions, type) ? PermissionDenied : NotPresent;
            return result;
        }
        result.frame = entry->frame;
    }
    if (path) path->entry = entry;
    if (!allowed(permissions, type)) {
        result.status = PermissionDenied;
        return result;
    }
    result.physical = ram.resolve(*result.frame, result.offset, {pid, vpn});
    entry->referenced = true;
    if (type == AccessType::Write) entry->dirty = true;
    result.status = Success;
    return result;
}
} // namespace kernelx
