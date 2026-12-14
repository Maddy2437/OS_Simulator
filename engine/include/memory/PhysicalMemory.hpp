#pragma once
#include "memory/MemoryTypes.hpp"
#include <map>

namespace kernelx {
struct FrameOwner {
    ProcessId pid;
    VirtualPage vpn;
    auto operator<=>(const FrameOwner&) const = default;
};

struct PhysicalSnapshot {
    std::uint64_t total;
    std::uint64_t allocated;
    std::uint64_t free;
    double utilization;
    std::map<FrameId, FrameOwner> owners;
    bool operator==(const PhysicalSnapshot&) const = default;
};

// Only allocated frames consume host storage. The first gap is the next automatic choice.
class FrameAllocator {
public:
    explicit FrameAllocator(std::uint64_t count);
    [[nodiscard]] std::optional<FrameId> acquire(FrameOwner owner, std::optional<FrameId> requested = {});
    void release(FrameId frame, FrameOwner expected);
    void reset() noexcept;
    [[nodiscard]] std::optional<FrameOwner> owner(FrameId frame) const;
    [[nodiscard]] std::uint64_t count() const noexcept { return count_; }
    [[nodiscard]] const auto& owners() const noexcept { return owners_; }
    [[nodiscard]] PhysicalSnapshot snapshot() const;
private:
    void validate(FrameId frame) const;
    std::uint64_t count_;
    std::uint64_t first_free_ = 0;
    std::map<FrameId, FrameOwner> owners_;
};

class PhysicalMemory {
public:
    explicit PhysicalMemory(MemoryConfig config);
    [[nodiscard]] std::uint64_t page_size() const noexcept { return config_.page_size; }
    [[nodiscard]] PhysicalSnapshot snapshot() const { return frames_.snapshot(); }
    [[nodiscard]] PhysicalAddress resolve(FrameId frame, std::uint64_t offset, FrameOwner expected) const;
private:
    friend class MemoryManager;
    friend class StateCodec;
    MemoryConfig config_;
    FrameAllocator frames_;
};
} // namespace kernelx
