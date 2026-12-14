#pragma once
#include "memory/PageTable.hpp"
#include "memory/PhysicalMemory.hpp"
#include <functional>

namespace kernelx {
enum class TlbOutcome { Bypass, Hit, Miss };

struct TlbStatistics {
    std::uint64_t lookups = 0, hits = 0, misses = 0, evictions = 0, invalidations = 0;
    [[nodiscard]] double hit_ratio() const noexcept;
    [[nodiscard]] double miss_ratio() const noexcept;
    bool operator==(const TlbStatistics&) const = default;
};

struct TlbEntry {
    FrameOwner page;
    FrameId frame;
    Permissions permissions;
    std::uint64_t last_use;
    bool valid = true;
    bool operator==(const TlbEntry&) const = default;
};

// A cache line borrows the stable map node solely to update its reference and dirty bits.
// Invalidate before unmapping, erasing or modifying permissions. Snapshots contain no borrows.
struct TlbLine {
    TlbEntry entry;
    std::reference_wrapper<PageTableEntry> metadata;
};

class Tlb {
public:
    explicit Tlb(std::size_t capacity) : capacity_(capacity) {}
    Tlb(const Tlb&) = delete;
    Tlb& operator=(const Tlb&) = delete;
    [[nodiscard]] std::size_t capacity() const noexcept { return capacity_; }
    [[nodiscard]] std::size_t size() const noexcept { return lines_.size(); }
    [[nodiscard]] const TlbStatistics& statistics() const noexcept { return stats_; }
    [[nodiscard]] std::optional<TlbLine> lookup(FrameOwner page);
    // Returns only a displaced line. Updating an existing key consumes no additional slot.
    [[nodiscard]] std::optional<TlbEntry> insert(FrameOwner page, PageTableEntry& resident);
    [[nodiscard]] std::optional<TlbEntry> invalidate(FrameOwner page);
    [[nodiscard]] std::vector<TlbEntry> invalidate_space(ProcessId pid);
    [[nodiscard]] std::vector<TlbEntry> flush();
    [[nodiscard]] std::vector<TlbEntry> entries() const;
    void reset() noexcept;

private:
    friend class StateCodec;
    std::size_t capacity_;
    std::uint64_t sequence_ = 0;
    std::map<FrameOwner, TlbLine> lines_;
    TlbStatistics stats_;
};
} // namespace kernelx
