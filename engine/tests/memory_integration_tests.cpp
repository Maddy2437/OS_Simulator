#include "process/ProcessManager.hpp"
#include "scheduler/Simulation.hpp"
#include <gtest/gtest.h>
#include <tuple>
#include <random>
#include <set>

namespace kernelx {
namespace {
constexpr VirtualPage page{2};
constexpr VirtualAddress address{554};

void check_ownership(const ProcessManager& os) {
    const auto snapshot = os.memory().snapshot();
    const auto& ram = snapshot.physical;
    std::size_t live = 0;
    for (const auto& [pid, pcb] : os.table().entries()) {
        const bool alive = pcb.state != ProcessState::Terminated;
        EXPECT_EQ(os.memory().has_space(pid), alive);
        if (alive) ++live;
    }
    EXPECT_EQ(snapshot.spaces.size(), live);
    std::set<FrameId> seen;
    for (const auto& space : snapshot.spaces) {
        EXPECT_EQ(space.pages, space.mapped + space.unmapped);
        EXPECT_EQ(space.mapped, space.frames.size());
        for (const auto& [vpn, entry] : space.entries) {
            if (!entry.frame) continue;
            EXPECT_TRUE(seen.insert(*entry.frame).second);
            EXPECT_LT(static_cast<std::uint64_t>(*entry.frame), ram.total);
            ASSERT_TRUE(ram.owners.contains(*entry.frame));
            EXPECT_EQ(ram.owners.at(*entry.frame), (FrameOwner{space.pid, vpn}));
        }
    }
    EXPECT_EQ(seen.size(), ram.allocated);
    EXPECT_EQ(ram.owners.size(), ram.allocated);
    EXPECT_EQ(ram.total, ram.free + ram.allocated);
}

TEST(MemoryLifecycle, CreationIncludesNewAndOversizedRequestsDoNotConsumePid) {
    ProcessManager os{MemoryConfig{12, 12, 128, 512, 4096}};
    EXPECT_THROW(os.create({"too big", 1, 0, 4097}), std::invalid_argument);
    EXPECT_EQ(os.kernel().pending(), 0u);
    auto id = os.create({"later", 1, 0, 129}, 9);
    EXPECT_EQ(id, ProcessId{1});
    EXPECT_EQ(os.get(id).state, ProcessState::New);
    ASSERT_TRUE(os.memory().has_space(id));
    EXPECT_EQ(os.memory().space(id).table().page_count(), 2u);
    EXPECT_EQ(os.memory().snapshot().physical.allocated, 0u);
    os.terminate(id);
    EXPECT_FALSE(os.memory().has_space(id));
    os.run();
    EXPECT_EQ(os.kernel().now(), 0);
    EXPECT_EQ(os.kernel().history().size(), 2u);
    EXPECT_EQ(memory_kind(os.kernel().history().front().payload()), MemoryKind::AddressSpaceCreated);
    EXPECT_EQ(memory_kind(os.kernel().history().back().payload()), MemoryKind::AddressSpaceDestroyed);
    check_ownership(os);
}

TEST(MemoryLifecycle, ScenarioFTerminatingOwnerPreservesPeerAndReusesLowestFrame) {
    ProcessManager os;
    auto& m = os.memory();
    auto a = os.create({"a", 8});
    auto b = os.create({"b", 3});
    ASSERT_EQ(m.allocate_page(a, page).frame, FrameId{0});
    ASSERT_EQ(m.allocate_page(b, page).frame, FrameId{1});
    ASSERT_EQ(m.allocate_page(a, VirtualPage{0}).frame, FrameId{2});
    m.reserve_page(a, VirtualPage{1});
    EXPECT_EQ(m.write(a, address).physical, PhysicalAddress{42});
    const auto peer = m.space(b).snapshot();
    os.pause_at(1);
    os.run();
    os.terminate(a);
    EXPECT_FALSE(m.has_space(a));
    EXPECT_THROW((void)m.space(a), std::out_of_range);
    EXPECT_EQ(m.snapshot().physical.free, 63u);
    EXPECT_EQ(m.space(b).snapshot(), peer);
    EXPECT_EQ(m.read(b, address).physical, PhysicalAddress{298});
    EXPECT_EQ(m.allocate_page(b, VirtualPage{3}).frame, FrameId{0});
    EXPECT_FALSE(m.space(b).table().at(VirtualPage{3}).dirty);
    check_ownership(os);
    os.resume();
    EXPECT_EQ(os.kernel().now(), 4);
    EXPECT_TRUE(m.snapshot().spaces.empty());
    EXPECT_EQ(m.snapshot().physical.free, 64u);
}

TEST(MemoryLifecycle, ForkIsIndependentAndExecReplacesSpaceOnlyAfterValidation) {
    ProcessManager os;
    auto& m = os.memory();
    const auto parent = os.create({"parent", 10, 0, 1024});
    ASSERT_EQ(m.allocate_page(parent, page).frame, FrameId{0});
    os.pause_at(1);
    os.run();
    const auto child = os.fork(parent);
    EXPECT_EQ(m.space(child).snapshot().limit, 1024u);
    EXPECT_EQ(m.read(child, address).status, TranslationStatus::Unmapped);
    ASSERT_EQ(m.allocate_page(child, page).frame, FrameId{1});
    const auto before = m.snapshot();
    EXPECT_THROW(os.exec(parent, {"huge", 2, 0, 65537}), std::invalid_argument);
    EXPECT_THROW(os.exec(parent, {"bad", 0}), std::invalid_argument);
    EXPECT_EQ(m.snapshot(), before);
    os.exec(parent, {"new", 2, 0, 256});
    EXPECT_EQ(m.space(parent).snapshot().limit, 256u);
    EXPECT_TRUE(m.space(parent).table().entries().empty());
    EXPECT_EQ(m.read(parent, address).status, TranslationStatus::InvalidAddress);
    EXPECT_EQ(m.read(child, address).physical, PhysicalAddress{298});
    EXPECT_EQ(m.allocate_page(parent, VirtualPage{0}).frame, FrameId{0});
    os.exit(parent);
    EXPECT_FALSE(m.has_space(parent));
    EXPECT_TRUE(m.has_space(child));
    check_ownership(os);
    os.run();
    check_ownership(os);
}

TEST(MemoryLifecycle, BlockedTerminationReleasesFramesAndCancelsWakeup) {
    ProcessManager os;
    auto pid = os.create({"io", 3, 0, 0, IoPlan{1, 30}});
    ASSERT_TRUE(os.memory().allocate_page(pid, page).frame);
    os.pause_at(2);
    os.run();
    ASSERT_EQ(os.get(pid).state, ProcessState::Blocked);
    EXPECT_EQ(os.memory().read(pid, address).physical, PhysicalAddress{42});
    os.terminate(pid);
    os.resume();
    EXPECT_EQ(os.kernel().now(), 2);
    EXPECT_EQ(os.memory().snapshot().physical.free, 64u);
    check_ownership(os);
}

TEST(MemoryLifecycle, ResetDropsPendingEventsMappingsAndCountersButRetainsGeometry) {
    const MemoryConfig config{16, 16, 256, 1024, 32768};
    ProcessManager os{Scheduler{SchedulingAlgorithm::RoundRobin}, 1, config};
    auto& m = os.memory();
    const auto empty = m.snapshot();
    const auto pid = os.create({"a", 8});
    ASSERT_TRUE(m.allocate_page(pid, page).frame);
    EXPECT_TRUE(m.execute(pid, address).fault());
    ASSERT_GT(os.kernel().pending(), 0u);
    os.reset();
    EXPECT_EQ(m.snapshot(), empty);
    EXPECT_TRUE(m.faults().empty());
    EXPECT_EQ(os.kernel().pending(), 0u);
    EXPECT_TRUE(os.kernel().history().empty());
    EXPECT_EQ(os.create({"b", 1}), pid);
    EXPECT_EQ(m.allocate_page(pid, page).frame, FrameId{0});
    os.run();
    check_ownership(os);
}

TEST(MemoryEvents, ExactOrderMetadataAndOneFaultPerRejectedAccess) {
    ProcessManager os;
    auto& m = os.memory();
    auto pid = os.create({"job", 4});
    os.pause_at(2);
    os.run();
    ASSERT_EQ(m.allocate_page(pid, page, {true, false, false}, FrameId{5}).frame, FrameId{5});
    auto denied = m.write(pid, address);
    m.protect(pid, page, {});
    auto accepted = m.write(pid, address);
    EXPECT_EQ(accepted.physical, PhysicalAddress{1322});
    os.resume();
    std::vector<std::pair<Tick, MemoryKind>> kinds;
    Sequence prior = 0;
    std::size_t failures = 0;
    for (std::size_t i = 0; i < os.kernel().history().size(); ++i) {
        const auto& event = os.kernel().history()[i];
        EXPECT_EQ(os.kernel().log().at(i).outcome, EventOutcome::Handled);
        const auto kind = memory_kind(event.payload());
        if (!kind) continue;
        EXPECT_GT(event.sequence(), prior);
        prior = event.sequence();
        kinds.emplace_back(event.timestamp(), *kind);
        if (const auto* notice = std::get_if<MemoryEvent>(&event.payload())) {
            EXPECT_EQ(notice->subject, pid);
            const auto& detail = m.detail(*notice);
            if (*kind == MemoryKind::PageFault || *kind == MemoryKind::PermissionViolation) {
                EXPECT_EQ(std::get<TranslationResult>(detail), denied);
                ++failures;
            }
            if (*kind == MemoryKind::PageUnmapped) {
                EXPECT_EQ(std::get<PageChange>(detail),
                          (PageChange{page, PageTableEntry{FrameId{5}, {}, true, true}}));
            }
        }
    }
    using K = MemoryKind;
    EXPECT_EQ(kinds, (std::vector<std::pair<Tick, MemoryKind>>{
        {0, K::AddressSpaceCreated}, {2, K::PageAllocated}, {2, K::PageMapped},
        {2, K::MemoryAccess}, {2, K::PageFault}, {2, K::PermissionViolation},
        {2, K::PermissionsChanged}, {2, K::MemoryAccess}, {4, K::PageUnmapped},
        {4, K::PageFreed}, {4, K::AddressSpaceDestroyed}}));
    EXPECT_EQ(failures, 2u);
    EXPECT_EQ(m.faults(), (std::vector<PageFault>{
        {pid, address, page, AccessType::Write, TranslationStatus::PermissionDenied, 2}}));
    EXPECT_EQ(m.statistics().faults, 1u);
    EXPECT_EQ(m.statistics().successful, 1u);
}

TEST(MemoryEvents, FailedLookupCannotAttachToAFuturePid) {
    ProcessManager os;
    const auto result = os.memory().read(ProcessId{1}, address);
    ASSERT_EQ(result.status, TranslationStatus::InvalidSpace);
    const auto pid = os.create({"new", 2});
    ASSERT_EQ(pid, ProcessId{1});
    os.run();
    EXPECT_EQ(os.memory().faults().size(), 1u);
    ASSERT_FALSE(os.get(pid).event_indices.empty());
    const auto first = os.get(pid).event_indices.front();
    EXPECT_EQ(memory_kind(os.kernel().history().at(first).payload()), MemoryKind::AddressSpaceCreated);
}

TEST(MemoryEvents, StatisticsPartitionAttemptsByTypeAndOutcome) {
    ProcessManager os;
    auto& m = os.memory();
    auto pid = os.create({"job", 4});
    EXPECT_TRUE(m.read(pid, address).fault());
    m.reserve_page(pid, page);
    EXPECT_TRUE(m.execute(pid, address).fault());
    ASSERT_TRUE(m.map_page(pid, page).frame);
    EXPECT_TRUE(m.execute(pid, address).fault());
    EXPECT_TRUE(m.read(pid, VirtualAddress{65536}).fault());
    EXPECT_TRUE(m.write(ProcessId{100}, address).fault());
    EXPECT_TRUE(m.write(pid, address).physical);
    EXPECT_TRUE(m.read(pid, address).physical);
    os.run();
    const auto s = m.statistics();
    EXPECT_EQ(s.reads, 3u);
    EXPECT_EQ(s.writes, 2u);
    EXPECT_EQ(s.executes, 2u);
    EXPECT_EQ(s.faults, 5u);
    EXPECT_EQ(s.successful, 2u);
    EXPECT_EQ(s.invalid_spaces, 1u);
    EXPECT_EQ(s.invalid_addresses, 1u);
    EXPECT_EQ(s.unmapped, 1u);
    EXPECT_EQ(s.not_present, 1u);
    EXPECT_EQ(s.permission_violations, 1u);
    EXPECT_EQ(s.reads + s.writes + s.executes, s.successful + s.faults);
    EXPECT_EQ(m.faults().size(), s.faults);
}

TEST(MemoryEvents, AllSixPoliciesRetainIdenticalTimelinesAndMetrics) {
    for (auto algorithm : algorithms) {
        SCOPED_TRACE(to_string(algorithm));
        auto jobs = scenario('F');
        const auto baseline = simulate(jobs, algorithm, {2, 1});
        ProcessManager os{Scheduler{algorithm, 2}, 1};
        for (const auto& job : jobs) {
            auto pid = os.create({"job", job.burst, job.priority, 0, job.io}, job.arrival);
            ASSERT_TRUE(os.memory().allocate_page(pid, page).frame);
            EXPECT_TRUE(os.memory().read(pid, address).physical);
            EXPECT_TRUE(os.memory().execute(pid, address).fault());
        }
        while (os.step()) check_ownership(os);
        EXPECT_EQ(gantt_chart(os), baseline.chart);
        EXPECT_EQ(measure(os, gantt_chart(os)), baseline.metrics);
        EXPECT_EQ(os.scheduler()->decisions(), baseline.decisions);
        EXPECT_EQ(os.memory().snapshot().physical.allocated, 0u);
    }
}

TEST(MemoryEvents, ResetAndBatchModesReproduceHistoryAndAllMemoryDetails) {
    ProcessManager os{Scheduler{SchedulingAlgorithm::RoundRobin, 2}, 1};
    auto replay = [&](std::size_t batch) {
        os.reset();
        auto& m = os.memory();
        auto a = os.create({"a", 4});
        auto b = os.create({"b", 2}, 1);
        auto first = m.allocate_page(a, page);
        auto second = m.allocate_page(b, page);
        os.pause_at(1);
        os.run();
        auto result = m.write(a, address);
        auto fault = m.execute(b, address);
        auto during = m.snapshot();
        while (os.run_for(batch)) {}
        std::vector<MemoryDetail> details;
        for (const auto& e : os.kernel().history()) {
            if (auto notice = std::get_if<MemoryEvent>(&e.payload())) details.push_back(m.detail(*notice));
        }
        return std::tuple{first, second, result, fault, during, m.snapshot(), m.faults(), details,
                          os.kernel().history(), os.kernel().state()};
    };
    const auto reference = replay(1024);
    for (std::size_t batch = 1; batch <= 12; ++batch) EXPECT_EQ(replay(batch), reference);
}

TEST(MemoryLifecycle, RandomizedOperationsKeepExactReverseMappings) {
    ProcessManager os{MemoryConfig{12, 10, 64, 1024, 4096}};
    auto& m = os.memory();
    std::mt19937 random(5019);
    for (int i = 0; i < 6; ++i) os.create({"job", 1});
    std::set<std::uint64_t> available;
    for (std::uint64_t i = 0; i < 16; ++i) available.insert(i);
    for (int step = 0; step < 1000; ++step) {
        const ProcessId pid{static_cast<int>(random() % 6 + 1)};
        const VirtualPage vpn{random() % 6};
        const auto& table = m.space(pid).table();
        if (table.contains(vpn)) {
            const auto frame = table.at(vpn).frame.value();
            available.insert(static_cast<std::uint64_t>(frame));
            m.free_page(pid, vpn);
        } else if (available.empty()) {
            EXPECT_EQ(m.allocate_page(pid, vpn).status, AllocationStatus::Exhausted);
        } else {
            const bool pin = random() % 2 == 0;
            const FrameId expected{pin ? *available.rbegin() : *available.begin()};
            const auto frame = m.allocate_page(pid, vpn, {}, pin ? std::optional{expected} : std::nullopt);
            ASSERT_EQ(frame.frame, expected);
            available.erase(static_cast<std::uint64_t>(expected));
        }
        check_ownership(os);
    }
    os.run();
    check_ownership(os);
}
} // namespace
} // namespace kernelx
