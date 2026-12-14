#include "process/ProcessManager.hpp"
#include <gtest/gtest.h>
#include <limits>

namespace kernelx {
namespace {
using enum TranslationStatus;
constexpr VirtualPage page{2};
constexpr VirtualAddress address{554};
constexpr Permissions read_only{true, false, false};

TEST(MemoryTranslation, ScenarioAOffsetIsUnchangedAndReadDoesNotDirty) {
    ProcessManager os;
    const auto pid = os.create({"job", 3});
    auto& memory = os.memory();
    ASSERT_EQ(memory.allocate_page(pid, page, {}, FrameId{5}).frame, FrameId{5});
    const auto& entry = memory.space(pid).table().at(page);
    EXPECT_FALSE(entry.referenced);
    const auto r = memory.read(pid, address);
    EXPECT_EQ(r, (TranslationResult{pid, address, page, 42, AccessType::Read, 0,
                                    Success, FrameId{5}, PhysicalAddress{1322}}));
    EXPECT_FALSE(r.fault());
    EXPECT_TRUE(entry.referenced);
    EXPECT_FALSE(entry.dirty);
    EXPECT_EQ(memory.read(pid, VirtualAddress{512}).physical, PhysicalAddress{1280});
    EXPECT_EQ(memory.read(pid, VirtualAddress{767}).physical, PhysicalAddress{1535});
    EXPECT_EQ(memory.read(pid, VirtualAddress{768}).status, Unmapped);
}

TEST(MemoryTranslation, ScenarioBIsolatesMappingsFlagsAndPermissions) {
    ProcessManager os;
    auto& m = os.memory();
    auto a = os.create({"same", 4});
    auto b = os.create({"same", 4});
    ASSERT_EQ(m.allocate_page(a, page).frame, FrameId{0});
    ASSERT_EQ(m.allocate_page(b, page, read_only).frame, FrameId{1});
    EXPECT_EQ(m.write(a, address).physical, PhysicalAddress{42});
    EXPECT_EQ(m.read(b, address).physical, PhysicalAddress{298});
    EXPECT_EQ(m.write(b, address).status, PermissionDenied);
    EXPECT_TRUE(m.space(a).table().at(page).dirty);
    EXPECT_FALSE(m.space(b).table().at(page).dirty);
    EXPECT_EQ(m.snapshot().physical.owners.at(FrameId{0}), (FrameOwner{a, page}));
    EXPECT_EQ(m.snapshot().physical.owners.at(FrameId{1}), (FrameOwner{b, page}));
}

TEST(MemoryTranslation, PreservesEveryOffsetWithReversedFrames) {
    ProcessManager os{MemoryConfig{12, 12, 64, 4096, 4096}};
    auto pid = os.create({"all", 1});
    auto& m = os.memory();
    for (std::uint64_t i = 0; i < 64; ++i) {
        ASSERT_EQ(m.allocate_page(pid, VirtualPage{i}, {}, FrameId{63 - i}).frame, FrameId{63 - i});
    }
    for (std::uint64_t va = 0; va < 4096; ++va) {
        const auto r = m.read(pid, VirtualAddress{va});
        const auto offset = va & 63;
        const auto pfn = 63 - (va >> 6);
        ASSERT_EQ(r.physical, PhysicalAddress{(pfn << 6) | offset});
        ASSERT_EQ(r.vpn, VirtualPage{va >> 6});
        ASSERT_EQ(r.offset, offset);
        ASSERT_EQ(r.frame, FrameId{pfn});
    }
    EXPECT_EQ(m.statistics().successful, 4096u);
    EXPECT_EQ(m.read(pid, VirtualAddress{4096}).status, InvalidAddress);
    os.run();
    EXPECT_EQ(m.snapshot().physical.free, 64u);
}

TEST(MemoryTranslation, HighAddressesDoNotWrapOrAllocateDenseStorage) {
    constexpr auto n = std::numeric_limits<std::uint64_t>::max();
    constexpr auto bytes = n - 255;
    ProcessManager os{MemoryConfig{64, 64, 256, bytes, bytes}};
    const auto pid = os.create({"high", 2});
    const VirtualPage high{(bytes - 1) / 256};
    const FrameId frame{bytes / 256 - 1};
    auto& m = os.memory();
    ASSERT_EQ(m.allocate_page(pid, high, {}, frame).frame, frame);
    const auto last = m.write(pid, VirtualAddress{bytes - 1});
    EXPECT_EQ(last.physical, PhysicalAddress{bytes - 1});
    EXPECT_EQ(last.offset, 255u);
    EXPECT_EQ(m.snapshot().physical.owners.size(), 1u);
    EXPECT_EQ(m.space(pid).table().entries().size(), 1u);
    EXPECT_EQ(m.read(pid, VirtualAddress{n}).status, InvalidAddress);
    EXPECT_THROW((void)m.allocate_page(pid, VirtualPage{0}, {}, FrameId{bytes / 256}), std::out_of_range);
}

TEST(MemoryFaults, ScenarioCMissingPageAndNonresidentReservationAreSeparate) {
    ProcessManager os;
    auto pid = os.create({"job", 10});
    auto& m = os.memory();
    os.pause_at(6);
    os.run();
    const auto miss = m.read(pid, address);
    EXPECT_EQ(miss.fault(), (PageFault{pid, address, page, AccessType::Read, Unmapped, 6}));
    EXPECT_FALSE(miss.physical);
    EXPECT_FALSE(miss.frame);
    EXPECT_FALSE(m.space(pid).table().contains(page));
    m.reserve_page(pid, page, read_only);
    const auto absent = m.write(pid, address);
    EXPECT_EQ(absent.fault(), (PageFault{pid, address, page, AccessType::Write, NotPresent, 6}));
    EXPECT_FALSE(absent.frame);
    EXPECT_FALSE(absent.physical);
    EXPECT_EQ(m.snapshot().physical.free, 64u);
    EXPECT_EQ(m.statistics().not_present, 1u);
    ASSERT_EQ(m.map_page(pid, page).frame, FrameId{0});
    EXPECT_EQ(m.read(pid, address).physical, PhysicalAddress{42});
    EXPECT_EQ(m.write(pid, address).status, PermissionDenied);
}

TEST(MemoryFaults, InvalidSpaceAddressAndPartialFinalPageNeverAlias) {
    ProcessManager os;
    auto pid = os.create({"partial", 5, 0, 257});
    auto& m = os.memory();
    ASSERT_EQ(m.allocate_page(pid, VirtualPage{1}).frame, FrameId{0});
    EXPECT_EQ(m.read(pid, VirtualAddress{256}).physical, PhysicalAddress{0});
    for (const VirtualAddress bad : {VirtualAddress{257}, VirtualAddress{65536}}) {
        auto r = m.write(pid, bad);
        EXPECT_EQ(r.status, InvalidAddress);
        EXPECT_FALSE(r.frame);
        EXPECT_FALSE(r.physical);
    }
    EXPECT_FALSE(m.space(pid).table().at(VirtualPage{1}).dirty);
    for (auto missing : {ProcessId{0}, ProcessId{42}}) {
        const auto r = m.execute(missing, address);
        EXPECT_EQ(r.status, InvalidSpace);
        EXPECT_FALSE(r.physical);
        EXPECT_FALSE(r.frame);
        EXPECT_EQ(r.fault()->pid, missing);
    }
    os.run();
    EXPECT_EQ(m.read(pid, address).status, InvalidSpace);
    os.run();
    EXPECT_EQ(os.kernel().now(), 5);
    EXPECT_EQ(m.statistics().invalid_spaces, 3u);
    EXPECT_EQ(m.statistics().invalid_addresses, 2u);
}

TEST(MemoryFaults, ScenarioDPermissionFailuresPreserveEntryAndFrame) {
    ProcessManager os;
    auto pid = os.create({"secure", 2});
    auto& m = os.memory();
    ASSERT_EQ(m.allocate_page(pid, page, read_only).frame, FrameId{0});
    const auto before = m.snapshot();
    const auto denied = m.write(pid, address);
    EXPECT_EQ(denied.status, PermissionDenied);
    EXPECT_EQ(denied.frame, FrameId{0});
    EXPECT_FALSE(denied.physical);
    EXPECT_EQ(denied.fault(), (PageFault{pid, address, page, AccessType::Write, PermissionDenied, 0}));
    EXPECT_EQ(m.execute(pid, address).status, PermissionDenied);
    EXPECT_EQ(m.snapshot().spaces, before.spaces);
    EXPECT_EQ(m.snapshot().physical, before.physical);
    m.protect(pid, page, {false, false, true});
    EXPECT_EQ(m.read(pid, address).status, PermissionDenied);
    EXPECT_FALSE(m.space(pid).table().at(page).referenced);
    EXPECT_EQ(m.execute(pid, address).physical, PhysicalAddress{42});
    EXPECT_TRUE(m.space(pid).table().at(page).referenced);
    EXPECT_FALSE(m.space(pid).table().at(page).dirty);
    EXPECT_EQ(m.statistics().permission_violations, 3u);
    EXPECT_EQ(m.statistics().faults, 3u);
}

TEST(MemoryTranslation, EachPermissionIsIndependentAndDirtySurvivesProtectionChange) {
    for (unsigned mask = 0; mask < 8; ++mask) {
        const Permissions flags{bool(mask & 1), bool(mask & 2), bool(mask & 4)};
        ProcessManager os;
        const auto pid = os.create({"matrix", 1});
        auto& m = os.memory();
        ASSERT_TRUE(m.allocate_page(pid, page, flags).frame);
        const auto& entry = m.space(pid).table().at(page);
        EXPECT_EQ(m.read(pid, address).physical.has_value(), flags.read);
        EXPECT_EQ(m.write(pid, address).physical.has_value(), flags.write);
        EXPECT_EQ(m.execute(pid, address).physical.has_value(), flags.execute);
        EXPECT_EQ(entry.referenced, mask != 0);
        EXPECT_EQ(entry.dirty, flags.write);
        m.protect(pid, page, read_only);
        EXPECT_EQ(m.write(pid, address).status, PermissionDenied);
        EXPECT_EQ(entry.dirty, flags.write);
        m.unmap_page(pid, page);
        EXPECT_EQ(entry, (PageTableEntry{{}, read_only}));
        EXPECT_EQ(m.read(pid, address).status, NotPresent);
        EXPECT_EQ(m.map_page(pid, page).frame, FrameId{0});
        EXPECT_FALSE(entry.referenced);
        EXPECT_FALSE(entry.dirty);
    }
}

TEST(MemoryAllocation, ScenarioEExhaustionPreservesExistingMappingsAndRetryOrder) {
    ProcessManager os{MemoryConfig{16, 16, 256, 512, 65536}};
    auto pid = os.create({"job", 2});
    auto& m = os.memory();
    ASSERT_EQ(m.allocate_page(pid, VirtualPage{0}).frame, FrameId{0});
    ASSERT_EQ(m.allocate_page(pid, VirtualPage{1}).frame, FrameId{1});
    const auto full = m.snapshot();
    EXPECT_EQ(full.physical.free, 0u);
    EXPECT_EQ(m.allocate_page(pid, page), (AllocationResult{AllocationStatus::Exhausted, {}}));
    EXPECT_EQ(m.snapshot().physical, full.physical);
    EXPECT_EQ(m.snapshot().spaces, full.spaces);
    m.reserve_page(pid, page, read_only);
    EXPECT_EQ(m.map_page(pid, page).status, AllocationStatus::Exhausted);
    EXPECT_FALSE(m.space(pid).table().at(page).present());
    EXPECT_EQ(m.statistics().exhaustions, 2u);
    m.free_page(pid, VirtualPage{1});
    EXPECT_EQ(m.map_page(pid, page).frame, FrameId{1});
    EXPECT_EQ(m.read(pid, address).physical, PhysicalAddress{298});
    EXPECT_EQ(m.read(pid, VirtualAddress{256}).status, Unmapped);
}

TEST(MemoryAllocation, ConflictAndInvalidOperationsAreAtomic) {
    ProcessManager os;
    auto a = os.create({"a", 2});
    auto b = os.create({"b", 2});
    auto& m = os.memory();
    ASSERT_TRUE(m.allocate_page(a, page, {}, FrameId{3}).frame);
    const auto before = m.snapshot();
    const auto pending = os.kernel().pending();
    EXPECT_THROW((void)m.allocate_page(a, page), std::logic_error);
    EXPECT_THROW((void)m.allocate_page(b, page, {}, FrameId{3}), std::logic_error);
    EXPECT_THROW((void)m.allocate_page(b, page, {}, FrameId{64}), std::out_of_range);
    EXPECT_THROW((void)m.allocate_page(b, VirtualPage{256}), std::out_of_range);
    EXPECT_THROW((void)m.map_page(a, page), std::logic_error);
    EXPECT_THROW((void)m.map_page(b, page), std::out_of_range);
    EXPECT_THROW(m.free_page(b, page), std::out_of_range);
    EXPECT_THROW(m.protect(b, page, {}), std::out_of_range);
    EXPECT_THROW((void)m.allocate_page(ProcessId{9}, page), std::out_of_range);
    EXPECT_EQ(m.snapshot(), before);
    EXPECT_EQ(os.kernel().pending(), pending);
}

TEST(MemoryAllocation, SnapshotIsDetachedAndCountsBothKindsOfUnmappedPage) {
    ProcessManager os;
    const auto pid = os.create({"job", 10, 0, 769});
    auto& m = os.memory();
    ASSERT_EQ(m.allocate_page(pid, page, {}, FrameId{5}).frame, FrameId{5});
    m.reserve_page(pid, VirtualPage{3});
    const auto snapshot = m.snapshot();
    ASSERT_EQ(snapshot.spaces.size(), 1u);
    const auto& s = snapshot.spaces.front();
    EXPECT_EQ(s.pid, pid);
    EXPECT_EQ(s.pages, 4u);
    EXPECT_EQ(s.mapped, 1u);
    EXPECT_EQ(s.unmapped, 3u);
    EXPECT_EQ(s.entries.size(), 2u);
    EXPECT_EQ(s.frames, (std::vector<FrameId>{FrameId{5}}));
    EXPECT_DOUBLE_EQ(snapshot.physical.utilization, 1.5625);
    m.free_page(pid, page);
    EXPECT_TRUE(s.entries.at(page).present());
    EXPECT_EQ(m.snapshot().physical.free, 64u);
    EXPECT_EQ(m.snapshot().spaces.at(0).unmapped, 4u);
}
} // namespace
} // namespace kernelx
