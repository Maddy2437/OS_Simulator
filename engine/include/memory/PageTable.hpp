#pragma once
#include "memory/MemoryTypes.hpp"
#include <map>
#include <vector>

namespace kernelx {
struct PageTableEntry {
    std::optional<FrameId> frame{};
    Permissions permissions{};
    bool referenced = false;
    bool dirty = false;
    // Presence and PFN cannot disagree.
    [[nodiscard]] bool present() const noexcept { return frame.has_value(); }
    bool operator==(const PageTableEntry&) const = default;
};

class PageTable {
public:
    PageTable(std::uint64_t pages, std::uint64_t frames);
    void reserve(VirtualPage vpn, Permissions permissions);
    void map(VirtualPage vpn, FrameId frame);
    void unmap(VirtualPage vpn);
    void release(VirtualPage vpn);
    void protect(VirtualPage vpn, Permissions permissions);
    [[nodiscard]] bool contains(VirtualPage vpn) const;
    [[nodiscard]] const PageTableEntry& at(VirtualPage vpn) const;
    [[nodiscard]] const auto& entries() const noexcept { return entries_; }
    [[nodiscard]] std::uint64_t page_count() const noexcept { return pages_; }
private:
    friend class StateCodec;
    friend class AddressTranslator;
    void validate(VirtualPage vpn) const;
    std::uint64_t pages_;
    std::uint64_t frames_;
    std::map<VirtualPage, PageTableEntry> entries_;
};

struct SpaceSnapshot {
    ProcessId pid;
    std::uint64_t limit;
    std::uint64_t pages;
    std::uint64_t mapped;
    std::uint64_t unmapped;
    std::map<VirtualPage, PageTableEntry> entries;
    std::vector<FrameId> frames;
    bool operator==(const SpaceSnapshot&) const = default;
};

class VirtualAddressSpace {
public:
    VirtualAddressSpace(ProcessId pid, const MemoryConfig& config, std::uint64_t requested);
    [[nodiscard]] bool valid(VirtualAddress address) const noexcept;
    [[nodiscard]] const PageTable& table() const noexcept { return table_; }
    [[nodiscard]] SpaceSnapshot snapshot() const;
private:
    friend class StateCodec;
    friend class MemoryManager;
    friend class AddressTranslator;
    ProcessId pid_;
    std::uint64_t limit_;
    PageTable table_;
};
} // namespace kernelx
