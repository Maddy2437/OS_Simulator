#include "memory/PhysicalMemory.hpp"
#include <algorithm>
#include <stdexcept>

namespace kernelx {
FrameAllocator::FrameAllocator(std::uint64_t count) : count_(count) {
    if (!count) throw std::invalid_argument("no physical frames");
}

void FrameAllocator::validate(FrameId frame) const {
    if (static_cast<std::uint64_t>(frame) >= count_) throw std::out_of_range("invalid frame");
}

std::optional<FrameOwner> FrameAllocator::owner(FrameId frame) const {
    validate(frame);
    const auto it = owners_.find(frame);
    if (it == owners_.end()) return {};
    return it->second;
}

std::optional<FrameId> FrameAllocator::acquire(FrameOwner owner, std::optional<FrameId> requested) {
    if (number(owner.pid) <= 0) throw std::invalid_argument("invalid owner");
    if (requested) validate(*requested);
    else if (first_free_ == count_) return {};
    const auto id = requested.value_or(FrameId{first_free_});
    const auto [it, inserted] = owners_.emplace(id, owner);
    if (!inserted) throw std::logic_error("frame already allocated");
    if (id == FrameId{first_free_}) {
        auto next = it;
        while (next != owners_.end() && next->first == FrameId{first_free_}) {
            ++first_free_;
            ++next;
        }
    }
    return id;
}

void FrameAllocator::release(FrameId frame, FrameOwner expected) {
    if (owner(frame) != expected) throw std::logic_error("free frame or incorrect owner");
    owners_.erase(frame);
    first_free_ = std::min(first_free_, static_cast<std::uint64_t>(frame));
}

void FrameAllocator::reset() noexcept {
    owners_.clear();
    first_free_ = 0;
}

PhysicalSnapshot FrameAllocator::snapshot() const {
    const auto allocated = static_cast<std::uint64_t>(owners_.size());
    return {count_, allocated, count_ - allocated,
            100.0 * static_cast<double>(allocated) / static_cast<double>(count_), owners_};
}

PhysicalMemory::PhysicalMemory(MemoryConfig config) : config_(config), frames_(config.frame_count()) {}

PhysicalAddress PhysicalMemory::resolve(FrameId frame, std::uint64_t offset, FrameOwner expected) const {
    if (offset >= config_.page_size) throw std::out_of_range("offset beyond frame");
    if (frames_.owner(frame) != expected) throw std::logic_error("frame ownership mismatch");
    // Validated frame count and offset imply this byte is strictly below physical_bytes.
    return PhysicalAddress{static_cast<std::uint64_t>(frame) * config_.page_size + offset};
}
} // namespace kernelx
