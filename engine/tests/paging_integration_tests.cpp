#include "process/ProcessManager.hpp"
#include "scheduler/Simulation.hpp"
#include <gtest/gtest.h>
#include <random>

namespace kernelx {
namespace {
using enum ReplacementAlgorithm;
constexpr VirtualPage a{1}, b{2}, c{3};
constexpr VirtualAddress va{298}, vb{554}, vc{810};
MemoryConfig paging(ReplacementAlgorithm algorithm = Fifo, std::size_t lines = 4) {
    MemoryConfig config;
    config.physical_bytes = 512;
    config.replacement = algorithm;
    config.tlb_capacity = lines;
    return config;
}

TEST(PagingAccess, ResidentMissThenHitsPreserveOffsetsAndDirtyBit) {
    ProcessManager os{paging()};
    auto& m = os.memory();
    auto p = os.create({"p", 10});
    ASSERT_EQ(m.allocate_page(p, a, {true, true, true}, FrameId{1}).frame, FrameId{1});
    EXPECT_DOUBLE_EQ(m.performance().fault_rate(), 0);
    EXPECT_EQ(m.read(p, va).physical, PhysicalAddress{298});
    EXPECT_EQ(m.references().back().tlb, TlbOutcome::Miss);
    EXPECT_FALSE(m.space(p).table().at(a).dirty);
    EXPECT_EQ(m.write(p, VirtualAddress{511}).physical, PhysicalAddress{511});
    EXPECT_EQ(m.execute(p, VirtualAddress{256}).physical, PhysicalAddress{256});
    EXPECT_TRUE(m.space(p).table().at(a).referenced);
    EXPECT_TRUE(m.space(p).table().at(a).dirty);
    auto stats = m.performance();
    EXPECT_EQ(stats.tlb.lookups, 3u);
    EXPECT_EQ(stats.tlb.hits, 2u);
    EXPECT_DOUBLE_EQ(stats.tlb.hit_ratio(), 2.0 / 3);
    EXPECT_DOUBLE_EQ(stats.tlb.miss_ratio(), 1.0 / 3);
    EXPECT_EQ(stats.page_hits, 3u);
    EXPECT_EQ(stats.page_faults, 0u);
    EXPECT_EQ(stats.free_frames, 1u);
    EXPECT_EQ(stats.loads, 1u);
}

TEST(PagingAccess, CachedPermissionsAndChangesAreEnforcedEvenOnPartialPages) {
    ProcessManager os{paging()};
    auto& m = os.memory();
    auto p = os.create({"p", 5, 0, 299});
    m.reserve_page(p, a, {true, false, false});
    EXPECT_EQ(m.read(p, va).physical, PhysicalAddress{42});
    EXPECT_EQ(m.write(p, va).status, TranslationStatus::PermissionDenied);
    EXPECT_EQ(m.references().back().tlb, TlbOutcome::Hit);
    EXPECT_EQ(m.execute(p, va).status, TranslationStatus::PermissionDenied);
    EXPECT_EQ(m.read(p, VirtualAddress{299}).status, TranslationStatus::InvalidAddress);
    EXPECT_EQ(m.references().back().tlb, TlbOutcome::Bypass);
    EXPECT_FALSE(m.space(p).table().at(a).dirty);
    m.protect(p, a, {false, true, false});
    EXPECT_EQ(m.tlb().size(), 0u);
    EXPECT_EQ(m.read(p, va).status, TranslationStatus::PermissionDenied);
    EXPECT_EQ(m.tlb().size(), 0u);
    EXPECT_EQ(m.write(p, va).physical, PhysicalAddress{42});
    EXPECT_EQ(m.read(p, va).status, TranslationStatus::PermissionDenied);
    EXPECT_FALSE(m.references().back().result.physical);
    EXPECT_TRUE(m.space(p).table().at(a).dirty);
    EXPECT_EQ(m.performance().page_references, 2u);
    EXPECT_EQ(m.performance().tlb, (TlbStatistics{6, 3, 3, 0, 1}));
    EXPECT_EQ(m.statistics().permission_violations, 4u);
}

TEST(PagingAccess, TlbCapacityEvictsTranslationsOnly) {
    ProcessManager os{paging(Fifo, 1)};
    auto& m = os.memory();
    auto p = os.create({"p", 10});
    for (auto page : {a, b}) m.reserve_page(p, page);
    EXPECT_EQ(m.read(p, va).resolution, FaultResolution::Loaded);
    EXPECT_EQ(m.read(p, vb).resolution, FaultResolution::Loaded);
    EXPECT_EQ(m.read(p, va).resolution, FaultResolution::None);
    EXPECT_EQ(m.references().back().tlb, TlbOutcome::Miss);
    EXPECT_EQ(m.performance().tlb, (TlbStatistics{3, 0, 3, 2, 0}));
    EXPECT_EQ(m.performance().evictions, 0u);
    EXPECT_EQ(m.performance().page_hits, 1u);
    EXPECT_EQ(m.performance().page_faults, 2u);
    EXPECT_DOUBLE_EQ(m.performance().fault_rate(), 2.0 / 3);
    os.pause_at(0);
    os.run();
    std::vector<FrameOwner> displaced;
    for (const auto& e : os.kernel().history()) {
        if (memory_kind(e.payload()) == MemoryKind::TlbEntryEvicted) {
            displaced.push_back(std::get<TlbEntry>(m.detail(std::get<MemoryEvent>(e.payload()))).page);
        }
    }
    EXPECT_EQ(displaced, (std::vector<FrameOwner>{{p, a}, {p, b}}));
}

TEST(PagingAccess, SameVpnAcrossProcessesAndReloadAfterCrossProcessEviction) {
    ProcessManager os{paging()};
    auto& m = os.memory();
    auto p = os.create({"p", 5}), q = os.create({"q", 5});
    m.reserve_page(p, a);
    m.reserve_page(q, a);
    m.reserve_page(q, b);
    EXPECT_EQ(m.read(p, va).physical, PhysicalAddress{42});
    EXPECT_EQ(m.read(q, va).physical, PhysicalAddress{298});
    EXPECT_EQ(m.read(p, va).physical, PhysicalAddress{42});
    EXPECT_EQ(m.read(q, va).physical, PhysicalAddress{298});
    EXPECT_EQ(m.read(q, vb).physical, PhysicalAddress{42});
    EXPECT_FALSE(m.space(p).table().at(a).present());
    EXPECT_EQ(m.frame_owners().at(FrameId{0}), (FrameOwner{q, b}));
    EXPECT_EQ(m.read(p, va).physical, PhysicalAddress{298});
    EXPECT_EQ(m.references().back().tlb, TlbOutcome::Miss);
    EXPECT_EQ(m.references().back().result.resolution, FaultResolution::Replaced);
    EXPECT_EQ(m.performance().tlb, (TlbStatistics{6, 2, 4, 0, 2}));
    EXPECT_EQ(m.performance().evictions, 2u);
}

TEST(PagingAccess, InvalidUnreservedAndForbiddenReferencesDoNotDisplacePages) {
    ProcessManager os{paging()};
    auto& m = os.memory();
    auto p = os.create({"p", 10});
    ASSERT_TRUE(m.allocate_page(p, a).frame);
    ASSERT_TRUE(m.allocate_page(p, b).frame);
    m.reserve_page(p, c, {true, false, false});
    const auto original = m.snapshot();
    EXPECT_EQ(m.write(p, vc).status, TranslationStatus::PermissionDenied);
    EXPECT_EQ(m.read(p, VirtualAddress{1}).status, TranslationStatus::Unmapped);
    EXPECT_EQ(m.read(p, VirtualAddress{65536}).status, TranslationStatus::InvalidAddress);
    EXPECT_EQ(m.read(ProcessId{99}, vc).status, TranslationStatus::InvalidSpace);
    for (const auto& r : m.references()) {
        EXPECT_EQ(r.result.resolution, FaultResolution::None);
        EXPECT_FALSE(r.result.physical);
        EXPECT_FALSE(r.replacement);
    }
    EXPECT_EQ(m.snapshot().spaces, original.spaces);
    EXPECT_EQ(m.snapshot().physical, original.physical);
    EXPECT_EQ(m.tlb().size(), 0u);
    EXPECT_EQ(m.performance().tlb.misses, 2u);
    EXPECT_EQ(m.performance().page_references, 0u);
    EXPECT_EQ(m.statistics().faults, 4u);
    EXPECT_EQ(m.performance().evictions, 0u);
}

TEST(PagingFault, CapacityFailureAndNoEligibleLocalVictimPreserveTheOldOwners) {
    for (auto policy : {FreeOnly, Fifo, Lru}) {
        auto config = paging(policy);
        config.scope = ReplacementScope::Local;
        ProcessManager os{config};
        auto& m = os.memory();
        auto p = os.create({"p", 10}), q = os.create({"q", 10});
        for (auto page : {a, b}) m.reserve_page(p, page);
        m.reserve_page(q, a);
        EXPECT_EQ(m.write(p, va).resolution, FaultResolution::Loaded);
        EXPECT_EQ(m.read(p, vb).resolution, FaultResolution::Loaded);
        const auto original = m.snapshot();
        const auto result = m.read(q, va);
        EXPECT_EQ(result.status, TranslationStatus::NotPresent);
        EXPECT_FALSE(result.physical);
        EXPECT_EQ(result.resolution, policy == FreeOnly ? FaultResolution::Exhausted :
                                                      FaultResolution::NoEligibleVictim);
        EXPECT_EQ(m.snapshot().spaces, original.spaces);
        EXPECT_EQ(m.snapshot().translations, original.translations);
        EXPECT_EQ(m.snapshot().physical, original.physical);
        EXPECT_EQ(m.performance().exhausted, policy == FreeOnly ? 1u : 0u);
        EXPECT_EQ(m.performance().no_victim, policy == FreeOnly ? 0u : 1u);
        EXPECT_EQ(m.performance().page_faults, 3u);
        EXPECT_EQ(m.performance().write_backs, 0u);
        m.free_page(p, b);
        EXPECT_EQ(m.read(q, va).physical, PhysicalAddress{298});
    }
}

TEST(PagingFault, LocalReplacementSkipsOlderPagesOfPeers) {
    auto config = paging();
    config.scope = ReplacementScope::Local;
    ProcessManager os{config};
    auto& m = os.memory();
    auto p = os.create({"p", 10}), q = os.create({"q", 10});
    ASSERT_TRUE(m.allocate_page(p, a).frame);
    ASSERT_TRUE(m.allocate_page(q, a).frame);
    m.reserve_page(q, b);
    EXPECT_EQ(m.read(q, vb).frame, FrameId{1});
    EXPECT_EQ(m.space(p).table().at(a).frame, FrameId{0});
    EXPECT_FALSE(m.space(q).table().at(a).present());
}

TEST(PagingFault, ExactDirtyEvictionSequenceAndFaultRetryAccounting) {
    ProcessManager os{paging()};
    auto& m = os.memory();
    auto p = os.create({"p", 10});
    for (auto page : {a, b, c}) m.reserve_page(p, page);
    ASSERT_EQ(m.read(p, va).physical, PhysicalAddress{42});
    ASSERT_EQ(m.write(p, va).physical, PhysicalAddress{42});
    ASSERT_EQ(m.read(p, vb).physical, PhysicalAddress{298});
    os.pause_at(3);
    os.run();
    const auto response = m.read(p, vc);
    ASSERT_EQ(response.resolution, FaultResolution::Replaced);
    EXPECT_EQ(response.physical, PhysicalAddress{42});
    EXPECT_EQ(m.space(p).table().at(a), PageTableEntry{});
    EXPECT_FALSE(m.space(p).table().at(c).dirty);
    ASSERT_EQ(m.faults().size(), 3u);
    EXPECT_EQ(m.faults().back(), (PageFault{p, vc, c, AccessType::Read, TranslationStatus::NotPresent, 3}));
    os.pause_at(3);
    os.run();
    using enum MemoryKind;
    std::vector<MemoryKind> kinds;
    for (const auto& e : os.kernel().history()) {
        const auto* notice = std::get_if<MemoryEvent>(&e.payload());
        if (!notice || e.timestamp() != 3) continue;
        kinds.push_back(notice->kind);
        if (notice->kind == DirtyPageWriteBack || notice->kind == PageEvicted || notice->kind == PageReplacement) {
            EXPECT_EQ(std::get<ReplacementInfo>(m.detail(*notice)),
                      (ReplacementInfo{{{p, a}, FrameId{0}}, {p, c}, Fifo, true}));
        }
        if (notice->kind == PageFault) { EXPECT_FALSE(std::get<TranslationResult>(m.detail(*notice)).physical); }
        if (notice->kind == MemoryAccess) { EXPECT_EQ(std::get<TranslationResult>(m.detail(*notice)), response); }
    }
    EXPECT_EQ(kinds, (std::vector<MemoryKind>{PageReference, TlbMiss, PageFault, DirtyPageWriteBack,
        TlbInvalidated, PageUnmapped, PageEvicted, PageReplacement, PageMapped, PageLoaded,
        TlbEntryInserted, MemoryAccess}));
    EXPECT_EQ(m.statistics().successful, 4u);
    EXPECT_EQ(m.statistics().resolved, 3u);
    EXPECT_EQ(m.statistics().faults, 3u);
    EXPECT_EQ(m.performance().tlb.lookups, 4u);
    EXPECT_EQ(m.performance().dirty_evictions, 1u);
    EXPECT_EQ(m.read(p, va).physical, PhysicalAddress{298});
    EXPECT_EQ(m.performance().write_backs, 1u);
    EXPECT_EQ(m.performance().evictions, 2u);
    EXPECT_FALSE(m.space(p).table().at(a).dirty);
}

TEST(PagingLifecycle, ManualRemappingFreeAndFlushCannotLeaveCachedOwners) {
    ProcessManager os{paging()};
    auto& m = os.memory();
    auto p = os.create({"p", 10});
    m.reserve_page(p, a);
    ASSERT_EQ(m.read(p, va).physical, PhysicalAddress{42});
    m.unmap_page(p, a);
    EXPECT_EQ(m.tlb().size(), 0u);
    ASSERT_EQ(m.map_page(p, a, FrameId{1}).frame, FrameId{1});
    EXPECT_EQ(m.read(p, va).physical, PhysicalAddress{298});
    m.invalidate_tlb(p, a);
    EXPECT_EQ(m.read(p, va).physical, PhysicalAddress{298});
    m.flush_tlb();
    EXPECT_EQ(m.read(p, va).physical, PhysicalAddress{298});
    m.free_page(p, a);
    EXPECT_EQ(m.read(p, va).status, TranslationStatus::Unmapped);
    EXPECT_EQ(m.performance().tlb, (TlbStatistics{5, 0, 5, 0, 4}));
    EXPECT_EQ(m.performance().free_frames, 2u);
}

TEST(PagingLifecycle, ForkExecTerminationAndResetClearOnlyTheIntendedMappings) {
    ProcessManager os{Scheduler{SchedulingAlgorithm::RoundRobin, 2}, 0, paging(Lru)};
    auto& m = os.memory();
    const auto empty = m.snapshot();
    auto p = os.create({"p", 10});
    m.reserve_page(p, a);
    EXPECT_EQ(m.write(p, va).frame, FrameId{0});
    os.pause_at(1);
    os.run();
    auto q = os.fork(p);
    EXPECT_EQ(m.read(q, va).status, TranslationStatus::Unmapped);
    m.reserve_page(q, a);
    EXPECT_EQ(m.read(q, va).frame, FrameId{1});
    os.exec(p, {"new", 6});
    EXPECT_EQ(m.read(p, va).status, TranslationStatus::Unmapped);
    ASSERT_EQ(m.tlb().size(), 1u);
    EXPECT_EQ(m.read(q, va).frame, FrameId{1});
    EXPECT_EQ(m.references().back().tlb, TlbOutcome::Hit);
    m.reserve_page(p, b);
    EXPECT_EQ(m.read(p, vb).frame, FrameId{0});
    os.terminate(q);
    EXPECT_FALSE(m.has_space(q));
    ASSERT_EQ(m.tlb().size(), 1u);
    EXPECT_EQ(m.tlb().entries().front().page.pid, p);
    EXPECT_EQ(m.read(p, vb).physical, PhysicalAddress{42});
    EXPECT_EQ(m.references().back().tlb, TlbOutcome::Hit);
    os.run();
    EXPECT_EQ(m.tlb().size(), 0u);
    EXPECT_EQ(m.performance().free_frames, 2u);
    EXPECT_EQ(m.performance().write_backs, 0u);
    os.reset();
    EXPECT_EQ(m.snapshot(), empty);
    EXPECT_TRUE(m.references().empty());
    EXPECT_TRUE(m.details().empty());
    EXPECT_TRUE(m.faults().empty());
    EXPECT_EQ(os.create({"again", 10}), p);
    m.reserve_page(p, b);
    EXPECT_EQ(m.read(p, vb).resolution, FaultResolution::Loaded);
}

TEST(PagingLifecycle, DirtyReplacementAtAnArrivalDoesNotChangeAnyCpuPolicy) {
    const auto jobs = scenario('F');
    for (auto algorithm : algorithms) {
        SCOPED_TRACE(to_string(algorithm));
        const auto baseline = simulate(jobs, algorithm, {2, 1});
        ProcessManager os{Scheduler{algorithm, 2}, 1, paging(Lru)};
        auto& m = os.memory();
        for (const auto& job : jobs) {
            auto pid = os.create({"job", job.burst, job.priority, 0, job.io}, job.arrival);
            m.reserve_page(pid, a);
            m.reserve_page(pid, b);
        }
        os.pause_at(1);
        os.run();
        ASSERT_EQ(os.kernel().now(), 1);
        ASSERT_TRUE(m.write(ProcessId{1}, va).physical);
        ASSERT_TRUE(m.read(ProcessId{2}, va).physical);
        ASSERT_TRUE(m.read(ProcessId{2}, va).physical);
        ASSERT_EQ(m.read(ProcessId{1}, vb).resolution, FaultResolution::Replaced);
        EXPECT_EQ(m.performance().write_backs, 1u);
        EXPECT_EQ(m.performance().tlb.hits, 1u);
        os.resume();
        EXPECT_EQ(gantt_chart(os), baseline.chart);
        EXPECT_EQ(measure(os, gantt_chart(os)), baseline.metrics);
        EXPECT_EQ(os.scheduler()->decisions(), baseline.decisions);
        EXPECT_EQ(m.tlb().size(), 0u);
        EXPECT_EQ(m.performance().free_frames, 2u);
    }
}

TEST(PagingLifecycle, MixedPressureMaintainsOwnerPermissionsAndFlagsAtEveryStep) {
    for (auto policy : {Fifo, Lru}) {
        ProcessManager os{paging(policy, 2)};
        auto& m = os.memory();
        auto p = os.create({"p", 10}), q = os.create({"q", 10});
        std::mt19937 rng(2747);
        for (int i = 0; i < 1000; ++i) {
            const auto pid = rng() % 2 ? p : q;
            const VirtualPage vpn{rng() % 5};
            const VirtualAddress address{static_cast<std::uint64_t>(vpn) * 256 + 17};
            const auto& table = m.space(pid).table();
            if (!table.contains(vpn)) m.reserve_page(pid, vpn);
            switch (rng() % 8) {
            case 0: m.free_page(pid, vpn); break;
            case 1: m.protect(pid, vpn, {true, rng() % 2 == 0, false}); break;
            case 2: m.invalidate_tlb(pid); break;
            case 3: if (table.at(vpn).present()) m.unmap_page(pid, vpn); break;
            case 4: (void)m.write(pid, address); break;
            default: (void)m.read(pid, address); break;
            }
            for (const auto& entry : m.tlb().entries()) {
                const auto& pte = m.space(entry.page.pid).table().at(entry.page.vpn);
                ASSERT_EQ(entry.frame, pte.frame);
                ASSERT_EQ(entry.permissions, pte.permissions);
                ASSERT_TRUE(pte.referenced);
                ASSERT_EQ(m.frame_owners().at(entry.frame), entry.page);
            }
            std::size_t present = 0;
            for (auto id : {p, q}) {
                for (const auto& [page, entry] : m.space(id).table().entries()) {
                    if (entry.frame) {
                        ++present;
                        ASSERT_EQ(m.frame_owners().at(*entry.frame), (FrameOwner{id, page}));
                    } else ASSERT_FALSE(entry.referenced || entry.dirty);
                }
            }
            ASSERT_EQ(present, m.frame_owners().size());
            ASSERT_LE(present, 2u);
        }
        os.run();
        EXPECT_TRUE(m.frame_owners().empty());
    }
}
} // namespace
} // namespace kernelx
