#include "memory/Tlb.hpp"
#include <gtest/gtest.h>

namespace kernelx {
namespace {
constexpr FrameOwner a{ProcessId{1}, VirtualPage{1}}, b{ProcessId{2}, VirtualPage{1}};
constexpr FrameOwner c{ProcessId{1}, VirtualPage{2}};
TEST(PagingTlb, EmptyCapacityAndRatios) {
    for (std::size_t n : {4u, 8u, 16u, 32u}) {
        Tlb tlb(n);
        EXPECT_EQ(tlb.capacity(), n);
        EXPECT_EQ(tlb.size(), 0u);
        EXPECT_DOUBLE_EQ(tlb.statistics().hit_ratio(), 0);
        EXPECT_DOUBLE_EQ(tlb.statistics().miss_ratio(), 0);
        EXPECT_FALSE(tlb.lookup(a));
        EXPECT_EQ(tlb.statistics().misses, 1u);
        EXPECT_DOUBLE_EQ(tlb.statistics().miss_ratio(), 1);
    }
}

TEST(PagingTlb, DisabledCacheAndInvalidEntries) {
    Tlb tlb(0);
    PageTableEntry pte{FrameId{0}};
    EXPECT_FALSE(tlb.insert(a, pte));
    EXPECT_FALSE(tlb.lookup(a));
    EXPECT_EQ(tlb.statistics(), TlbStatistics{});
    PageTableEntry absent;
    Tlb enabled(1);
    EXPECT_THROW((void)enabled.insert(a, absent), std::invalid_argument);
    EXPECT_THROW((void)enabled.insert({}, pte), std::invalid_argument);
    EXPECT_EQ(enabled.size(), 0u);
}

TEST(PagingTlb, SameVpnDifferentOwnersAndUpdateWithoutEviction) {
    PageTableEntry x{FrameId{0}}, y{FrameId{2}}, z{FrameId{5}, {true, false, true}};
    Tlb tlb(2);
    EXPECT_FALSE(tlb.insert(a, x));
    EXPECT_FALSE(tlb.insert(b, y));
    EXPECT_FALSE(tlb.insert(a, z));
    ASSERT_EQ(tlb.size(), 2u);
    const auto hit = tlb.lookup(a);
    ASSERT_TRUE(hit);
    EXPECT_TRUE(hit->entry.valid);
    EXPECT_EQ(hit->entry.frame, FrameId{5});
    EXPECT_EQ(hit->entry.permissions, z.permissions);
    EXPECT_EQ(tlb.lookup(b)->entry.frame, FrameId{2});
    EXPECT_EQ(tlb.statistics().evictions, 0u);
}

TEST(PagingTlb, LruEvictionAndDeterministicReset) {
    PageTableEntry x{FrameId{0}}, y{FrameId{1}}, z{FrameId{2}};
    Tlb tlb(2);
    for (int i = 0; i < 5; ++i) {
        tlb.reset();
        EXPECT_EQ(tlb.statistics(), TlbStatistics{});
        EXPECT_FALSE(tlb.insert(a, x));
        EXPECT_FALSE(tlb.insert(b, y));
        ASSERT_TRUE(tlb.lookup(a));
        EXPECT_EQ(tlb.insert(c, z)->page, b);
        EXPECT_FALSE(tlb.lookup(b));
        EXPECT_DOUBLE_EQ(tlb.statistics().hit_ratio(), 0.5);
        EXPECT_DOUBLE_EQ(tlb.statistics().miss_ratio(), 0.5);
        EXPECT_EQ(tlb.statistics().evictions, 1u);
        EXPECT_EQ(tlb.entries().front().last_use, 3u);
    }
}

TEST(PagingTlb, TargetedInvalidationAndFlushCountOnlyPresentKeys) {
    PageTableEntry x{FrameId{0}}, y{FrameId{1}}, z{FrameId{2}};
    Tlb tlb(3);
    EXPECT_FALSE(tlb.insert(a, x));
    EXPECT_FALSE(tlb.insert(b, y));
    EXPECT_FALSE(tlb.insert(c, z));
    EXPECT_TRUE(tlb.invalidate(a));
    EXPECT_FALSE(tlb.invalidate(a));
    auto removed = tlb.invalidate_space(a.pid);
    ASSERT_EQ(removed.size(), 1u);
    EXPECT_EQ(removed[0].page, c);
    EXPECT_TRUE(tlb.lookup(b));
    EXPECT_EQ(tlb.flush().size(), 1u);
    EXPECT_TRUE(tlb.entries().empty());
    EXPECT_EQ(tlb.statistics().invalidations, 3u);
    EXPECT_EQ(tlb.statistics().evictions, 0u);
}
} // namespace
} // namespace kernelx
