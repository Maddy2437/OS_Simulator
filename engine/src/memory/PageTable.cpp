#include "memory/PageTable.hpp"
#include <stdexcept>

namespace kernelx {
PageTable::PageTable(std::uint64_t pages, std::uint64_t frames) : pages_(pages), frames_(frames) {
    if (!pages || !frames) throw std::invalid_argument("empty page or frame domain");
}

void PageTable::validate(VirtualPage vpn) const {
    if (static_cast<std::uint64_t>(vpn) >= pages_) throw std::out_of_range("VPN outside address space");
}

bool PageTable::contains(VirtualPage vpn) const {
    validate(vpn);
    return entries_.contains(vpn);
}

const PageTableEntry& PageTable::at(VirtualPage vpn) const {
    validate(vpn);
    return entries_.at(vpn);
}

void PageTable::reserve(VirtualPage vpn, Permissions permissions) {
    validate(vpn);
    if (!entries_.emplace(vpn, PageTableEntry{{}, permissions}).second) {
        throw std::logic_error("duplicate virtual allocation");
    }
}

void PageTable::map(VirtualPage vpn, FrameId frame) {
    validate(vpn);
    if (static_cast<std::uint64_t>(frame) >= frames_) throw std::out_of_range("invalid PFN");
    auto& entry = entries_.at(vpn);
    if (entry.present()) throw std::logic_error("page already resident");
    entry.frame = frame;
}

void PageTable::unmap(VirtualPage vpn) {
    validate(vpn);
    auto& entry = entries_.at(vpn);
    if (!entry.present()) throw std::logic_error("page not resident");
    entry = PageTableEntry{{}, entry.permissions};
}

void PageTable::release(VirtualPage vpn) {
    if (at(vpn).present()) throw std::logic_error("unmap before releasing a page");
    entries_.erase(vpn);
}

void PageTable::protect(VirtualPage vpn, Permissions permissions) {
    validate(vpn);
    entries_.at(vpn).permissions = permissions;
}

VirtualAddressSpace::VirtualAddressSpace(ProcessId pid, const MemoryConfig& config, std::uint64_t requested)
    : pid_(pid), limit_(config.limit_for(requested)),
      table_(1 + (limit_ - 1) / config.page_size, config.frame_count()) {
    if (number(pid) <= 0) throw std::invalid_argument("invalid address space owner");
}

bool VirtualAddressSpace::valid(VirtualAddress address) const noexcept {
    return static_cast<std::uint64_t>(address) < limit_;
}

SpaceSnapshot VirtualAddressSpace::snapshot() const {
    SpaceSnapshot result{pid_, limit_, table_.page_count(), 0, table_.page_count(), table_.entries(), {}};
    for (const auto& [vpn, entry] : result.entries) {
        if (!entry.frame) continue;
        result.frames.push_back(*entry.frame);
        ++result.mapped;
        --result.unmapped;
    }
    return result;
}
} // namespace kernelx
