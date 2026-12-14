#include "memory/PhysicalMemory.hpp"
#include <gtest/gtest.h>
#include <limits>

namespace kernelx {
namespace {
constexpr FrameOwner first{ProcessId{1}, VirtualPage{2}};
constexpr FrameOwner other{ProcessId{2}, VirtualPage{2}};
constexpr auto max_bytes = std::numeric_limits<std::uint64_t>::max();

TEST(MemoryConfig, DefaultAndCustomLimits) {
    const MemoryConfig defaults;
    EXPECT_EQ(defaults.frame_count(), 64u);
    EXPECT_EQ(defaults.limit_for(0), 65536u);
    EXPECT_EQ(defaults.limit_for(257), 257u);
    EXPECT_THROW((void)defaults.limit_for(65537), std::invalid_argument);
    const MemoryConfig custom{10, 9, 128, 512, 1024};
    EXPECT_EQ(custom.frame_count(), 4u);
}

TEST(MemoryConfig, RejectsPageSizeZeroNonPowerAndMisalignment) {
    for (auto size : {0u, 3u, 96u, 131072u}) {
        MemoryConfig c;
        c.page_size = size;
        EXPECT_THROW(c.validate(), std::invalid_argument);
    }
    for (auto bytes : {0u, 257u, 65537u, 131072u}) {
        MemoryConfig c;
        c.physical_bytes = bytes;
        EXPECT_THROW(c.validate(), std::invalid_argument);
        c = MemoryConfig{};
        c.max_virtual_bytes = bytes;
        EXPECT_THROW(c.validate(), std::invalid_argument);
    }
}

TEST(MemoryConfig, ChecksWidthOnBothSidesAndLastByte) {
    for (auto bits : {0u, 8u, 65u, 256u}) {
        MemoryConfig c;
        c.virtual_bits = bits;
        EXPECT_THROW(c.validate(), std::invalid_argument);
        c = MemoryConfig{};
        c.physical_bits = bits;
        EXPECT_THROW(c.validate(), std::invalid_argument);
    }
    MemoryConfig c{64, 64, 1, max_bytes, max_bytes};
    EXPECT_EQ(PhysicalMemory(c).snapshot().free, max_bytes);
    c.physical_bits = 63;
    EXPECT_THROW(c.validate(), std::invalid_argument);
}

TEST(MemoryFrames, ExplicitPinsLowestFreeReuseExhaustionAndReset) {
    FrameAllocator frames{3};
    const auto empty = frames.snapshot();
    EXPECT_EQ(empty.free, 3u);
    EXPECT_TRUE(empty.owners.empty());
    EXPECT_EQ(frames.acquire(first, FrameId{1}), FrameId{1});
    EXPECT_EQ(frames.acquire(other), FrameId{0});
    const FrameOwner third{ProcessId{1}, VirtualPage{3}};
    EXPECT_EQ(frames.acquire(third), FrameId{2});
    const auto full = frames.snapshot();
    EXPECT_EQ(full.allocated, 3u);
    EXPECT_DOUBLE_EQ(full.utilization, 100);
    EXPECT_FALSE(frames.acquire(other));
    EXPECT_EQ(frames.snapshot(), full);
    frames.release(FrameId{1}, first);
    EXPECT_EQ(frames.acquire(first), FrameId{1});
    frames.reset();
    EXPECT_EQ(frames.snapshot(), empty);
    EXPECT_EQ(frames.acquire(first), FrameId{0});
}

TEST(MemoryFrames, InvalidIdentifiersDoubleAllocationAndWrongOwnersAreRejected) {
    EXPECT_THROW((void)FrameAllocator{0}, std::invalid_argument);
    FrameAllocator frames{3};
    EXPECT_THROW((void)frames.acquire(first, FrameId{3}), std::out_of_range);
    EXPECT_THROW(frames.release(FrameId{max_bytes}, first), std::out_of_range);
    EXPECT_THROW((void)frames.acquire({ProcessId{}, VirtualPage{0}}), std::invalid_argument);
    ASSERT_EQ(frames.acquire(first), FrameId{0});
    EXPECT_THROW((void)frames.acquire(other, FrameId{0}), std::logic_error);
    EXPECT_THROW(frames.release(FrameId{0}, other), std::logic_error);
    EXPECT_EQ(frames.owner(FrameId{0}), first);
    frames.release(FrameId{0}, first);
    EXPECT_THROW(frames.release(FrameId{0}, first), std::logic_error);
    EXPECT_FALSE(frames.owner(FrameId{0}));
}
} // namespace
} // namespace kernelx
