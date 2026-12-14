#include "memory/MemoryTypes.hpp"
#include <bit>
#include <stdexcept>

namespace kernelx {
std::string_view to_string(ReplacementAlgorithm algorithm) {
    using enum ReplacementAlgorithm;
    switch (algorithm) {
    case Manual: return "Manual";
    case FreeOnly: return "FreeOnly";
    case Fifo: return "FIFO";
    case Lru: return "LRU";
    case Optimal: return "Optimal";
    }
    throw std::invalid_argument("invalid page replacement algorithm");
}

void MemoryConfig::validate() const {
    (void)to_string(replacement);
    if (scope != ReplacementScope::Global && scope != ReplacementScope::Local) {
        throw std::invalid_argument("invalid replacement scope");
    }
    if (!virtual_bits || virtual_bits > 64 || !physical_bits || physical_bits > 64) {
        throw std::invalid_argument("address widths must be in [1,64]");
    }
    if (!std::has_single_bit(page_size)) throw std::invalid_argument("expected a power-of-two page size");
    const auto fits = [this](std::uint64_t size, unsigned bits) {
        // Compare the last byte. 2^64 itself cannot be represented in a uint64_t.
        return size && size % page_size == 0 && static_cast<unsigned>(std::bit_width(size - 1)) <= bits;
    };
    if (!fits(physical_bytes, physical_bits) || !fits(max_virtual_bytes, virtual_bits)) {
        throw std::invalid_argument("memory sizes must be positive, page aligned and fit their address widths");
    }
}

std::uint64_t MemoryConfig::frame_count() const {
    validate();
    return physical_bytes / page_size;
}

std::uint64_t MemoryConfig::limit_for(std::uint64_t requested) const {
    validate();
    if (requested > max_virtual_bytes) throw std::invalid_argument("process exceeds virtual address limit");
    return requested ? requested : max_virtual_bytes;
}

std::string_view to_string(TranslationStatus status) {
    using enum TranslationStatus;
    switch (status) {
    case Success: return "Success";
    case InvalidSpace: return "InvalidSpace";
    case InvalidAddress: return "InvalidAddress";
    case Unmapped: return "Unmapped";
    case NotPresent: return "NotPresent";
    case PermissionDenied: return "PermissionDenied";
    }
    throw std::invalid_argument("invalid translation status");
}

std::optional<PageFault> TranslationResult::fault() const {
    if (status == TranslationStatus::Success) return {};
    return PageFault{pid, address, vpn, access, status, at};
}
} // namespace kernelx
