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
        ProcessId pid, VirtualAddress address, AccessType type, Tick now) {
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
    auto& entries = space->second.table_.entries_;
    const auto found = entries.find(vpn);
    if (found == entries.end()) {
        result.status = Unmapped;
        return result;
    }
    auto& entry = found->second;
    if (!entry.present()) {
        result.status = NotPresent;
        return result;
    }
    result.frame = entry.frame;
    if (!allowed(entry.permissions, type)) {
        result.status = PermissionDenied;
        return result;
    }
    result.physical = ram.resolve(*entry.frame, result.offset, {pid, vpn});
    entry.referenced = true;
    if (type == AccessType::Write) entry.dirty = true;
    result.status = Success;
    return result;
}
} // namespace kernelx
