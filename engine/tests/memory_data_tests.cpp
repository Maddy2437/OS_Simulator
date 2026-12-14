#include "memory/AddressTranslator.hpp"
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
TEST(MemoryPageTable, ReservationMappingAndReleasePreservePermissions) {
    PageTable table{4, 3};
    const VirtualPage vpn{3};
    const Permissions read_only{true, false, false};
    EXPECT_FALSE(table.contains(vpn));
    table.reserve(vpn, read_only);
    EXPECT_FALSE(table.at(vpn).present());
    table.map(vpn, FrameId{0});
    EXPECT_EQ(table.at(vpn), (PageTableEntry{FrameId{0}, read_only}));
    table.protect(vpn, {false, false, true});
    EXPECT_TRUE(table.at(vpn).permissions.execute);
    table.unmap(vpn);
    EXPECT_FALSE(table.at(vpn).present());
    EXPECT_TRUE(table.at(vpn).permissions.execute);
    table.release(vpn);
    EXPECT_TRUE(table.entries().empty());
}

TEST(MemoryPageTable, InvalidPagesMissingEntriesAndDuplicateMappingsFail) {
    PageTable table{2, 2};
    const VirtualPage vpn{1};
    EXPECT_THROW(table.reserve(VirtualPage{2}, {}), std::out_of_range);
    EXPECT_THROW((void)table.at(vpn), std::out_of_range);
    EXPECT_THROW(table.map(vpn, FrameId{1}), std::out_of_range);
    table.reserve(vpn, {});
    EXPECT_THROW(table.reserve(vpn, {}), std::logic_error);
    EXPECT_THROW(table.unmap(vpn), std::logic_error);
    EXPECT_THROW(table.map(vpn, FrameId{2}), std::out_of_range);
    table.map(vpn, FrameId{1});
    EXPECT_THROW(table.map(vpn, FrameId{0}), std::logic_error);
    EXPECT_THROW(table.release(vpn), std::logic_error);
    EXPECT_EQ(table.at(vpn).frame, FrameId{1});
}

TEST(MemoryPageTable, PartialLastPageUsesExactByteLimit) {
    VirtualAddressSpace small{first.pid, MemoryConfig{}, 257};
    EXPECT_EQ(small.table().page_count(), 2u);
    EXPECT_TRUE(small.valid(VirtualAddress{256}));
    EXPECT_FALSE(small.valid(VirtualAddress{257}));
    EXPECT_EQ(small.snapshot().unmapped, 2u);
    EXPECT_THROW((void)(VirtualAddressSpace{ProcessId{}, MemoryConfig{}, 0}), std::invalid_argument);
}

TEST(MemoryPageTable, LargestByteCountHasNoRoundingOverflow) {
    VirtualAddressSpace huge{first.pid, MemoryConfig{64, 64, 1, max_bytes, max_bytes}, max_bytes};
    EXPECT_EQ(huge.table().page_count(), max_bytes);
    EXPECT_TRUE(huge.valid(VirtualAddress{max_bytes - 1}));
    EXPECT_FALSE(huge.valid(VirtualAddress{max_bytes}));
    EXPECT_TRUE(huge.table().entries().empty());
}

TEST(MemoryPageTable, InvalidAddressIsDistinctFromMissingMappingAndMissingSpace) {
    AddressSpaces spaces;
    MemoryConfig c;
    PhysicalMemory ram{c};
    spaces.try_emplace(first.pid, first.pid, c, 5);
    auto read = [&](ProcessId pid, VirtualAddress address) {
        return AddressTranslator::translate(spaces, ram, pid, address, AccessType::Read, 42);
    };
    EXPECT_EQ(read(first.pid, VirtualAddress{5}).status, TranslationStatus::InvalidAddress);
    EXPECT_EQ(read(first.pid, VirtualAddress{4}).status, TranslationStatus::Unmapped);
    EXPECT_EQ(read(other.pid, VirtualAddress{0}).status, TranslationStatus::InvalidSpace);
    EXPECT_FALSE(read(other.pid, VirtualAddress{0}).physical);
}
} // namespace
} // namespace kernelx
