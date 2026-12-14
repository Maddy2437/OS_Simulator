#include "memory/Tlb.hpp"
#include <algorithm>
#include <stdexcept>

namespace kernelx {
double TlbStatistics::hit_ratio() const noexcept {
    return lookups ? static_cast<double>(hits) / static_cast<double>(lookups) : 0;
}

double TlbStatistics::miss_ratio() const noexcept {
    return lookups ? static_cast<double>(misses) / static_cast<double>(lookups) : 0;
}

std::optional<TlbLine> Tlb::lookup(FrameOwner page) {
    if (!capacity_) return {};
    ++stats_.lookups;
    const auto found = lines_.find(page);
    if (found == lines_.end()) {
        ++stats_.misses;
        return {};
    }
    ++stats_.hits;
    found->second.entry.last_use = ++sequence_;
    return found->second;
}

std::optional<TlbEntry> Tlb::insert(FrameOwner page, PageTableEntry& resident) {
    if (!resident.frame || number(page.pid) <= 0) throw std::invalid_argument("invalid TLB mapping");
    if (!capacity_) return {};
    TlbLine line{{page, *resident.frame, resident.permissions, ++sequence_}, resident};
    lines_.insert_or_assign(page, line);
    if (lines_.size() <= capacity_) return {};
    const auto victim = std::ranges::min_element(lines_, {}, [](const auto& item) {
        return item.second.entry.last_use;
    });
    auto old = victim->second.entry;
    lines_.erase(victim);
    ++stats_.evictions;
    return old;
}

std::optional<TlbEntry> Tlb::invalidate(FrameOwner page) {
    const auto found = lines_.find(page);
    if (found == lines_.end()) return {};
    const auto old = found->second.entry;
    lines_.erase(found);
    ++stats_.invalidations;
    return old;
}

std::vector<TlbEntry> Tlb::invalidate_space(ProcessId pid) {
    std::vector<TlbEntry> removed;
    auto it = lines_.lower_bound({pid, VirtualPage{0}});
    while (it != lines_.end() && it->first.pid == pid) {
        removed.push_back(it->second.entry);
        it = lines_.erase(it);
        ++stats_.invalidations;
    }
    return removed;
}

std::vector<TlbEntry> Tlb::entries() const {
    std::vector<TlbEntry> result;
    for (const auto& [key, line] : lines_) result.push_back(line.entry);
    return result;
}

std::vector<TlbEntry> Tlb::flush() {
    auto removed = entries();
    stats_.invalidations += removed.size();
    lines_.clear();
    return removed;
}

void Tlb::reset() noexcept {
    lines_.clear();
    stats_ = {};
    sequence_ = 0;
}
} // namespace kernelx
