#include "debugger/SimulationSnapshot.hpp"
#include "scheduler/Simulation.hpp"
#include <gtest/gtest.h>

namespace kernelx {
namespace {
using enum ReplacementAlgorithm;
void resume_equal(ProcessManager& os) {
    const auto first = StateCodec::capture(os);
    auto restored = StateCodec::restore(first);
    EXPECT_EQ(StateCodec::capture(*restored), first);
    while (os.step()) {}
    while (restored->step()) {}
    EXPECT_EQ(StateCodec::capture(*restored), StateCodec::capture(os));
    EXPECT_EQ(gantt_chart(*restored), gantt_chart(os));
}

TEST(Snapshot, EmptyCreatedAndCompletedLifecyclesRoundTrip) {
    ProcessManager os;
    const auto before = StateCodec::capture(os);
    EXPECT_EQ(before.kernel.state.status, SimulationStatus::Created);
    resume_equal(os);
    EXPECT_EQ(os.kernel().status(), SimulationStatus::Completed);
    resume_equal(os);
    EXPECT_EQ(StateCodec::restore(before)->kernel().status(), SimulationStatus::Created);
}

TEST(Snapshot, RefusesExternalSelectorAndActiveOrFailedDispatch) {
    ProcessManager custom{0, [](const ReadyQueue& q, const ProcessTable&, Tick) { return q.entries().front(); }};
    EXPECT_THROW((void)StateCodec::capture(custom), std::invalid_argument);
    ProcessManager* active = nullptr;
    ProcessManager os{0, [&](const ReadyQueue&, const ProcessTable&, Tick) -> ProcessId {
        EXPECT_THROW((void)StateCodec::capture(*active), std::logic_error);
        throw std::runtime_error("intentional failure");
    }};
    active = &os;
    os.create({"job", 4});
    EXPECT_THROW(os.run(), std::runtime_error);
    EXPECT_THROW((void)StateCodec::capture(os), std::logic_error);
}

TEST(Snapshot, EveryBoundaryResumesAllSchedulersIncludingExpirySwitchAndIo) {
    for (auto algorithm : algorithms) {
        SCOPED_TRACE(to_string(algorithm));
        ProcessManager os{Scheduler{algorithm, 2}, 2};
        for (const auto& j : scenario('F')) os.create({"job", j.burst, j.priority, 0, j.io}, j.arrival);
        std::vector<SimulationSnapshot> snapshots;
        do {
            snapshots.push_back(StateCodec::capture(os));
        } while (os.step());
        for (const auto& snapshot : snapshots) {
            SCOPED_TRACE(snapshot.kernel.state.attempts);
            auto restored = StateCodec::restore(snapshot);
            ASSERT_EQ(StateCodec::capture(*restored), snapshot);
            while (restored->step()) {}
            ASSERT_EQ(StateCodec::capture(*restored), snapshots.back());
            EXPECT_EQ(gantt_chart(*restored), gantt_chart(os));
        }
    }
}

TEST(Snapshot, ForkWaitExecCancelledDeadlinesAndPidCounter) {
    ProcessManager os{Scheduler{SchedulingAlgorithm::RoundRobin, 3}, 1};
    auto p = os.create({"parent", 8});
    os.pause_at(1);
    os.run();
    os.exec(p, {"new", 5});
    const auto q = os.fork(p);
    os.wait(p, q);
    auto future = os.create({"later", 2}, 20);
    os.terminate(future);
    const auto checkpoint = StateCodec::capture(os);
    EXPECT_EQ(checkpoint.processes.at(p).waiting_for, q);
    EXPECT_EQ(checkpoint.processes.at(q).parent, p);
    auto clone = StateCodec::restore(checkpoint);
    EXPECT_EQ(clone->create({"another", 1}), ProcessId{4});
    os.create({"another", 1});
    EXPECT_EQ(StateCodec::capture(os), StateCodec::capture(*clone));
    resume_equal(os);
}

TEST(Snapshot, RestoredCacheRebindsPtesAfterOriginalOwnerIsDestroyed) {
    SimulationSnapshot saved{};
    {
        MemoryConfig cfg;
        cfg.physical_bytes = 512;
        cfg.replacement = Lru;
        cfg.tlb_capacity = 2;
        ProcessManager source{cfg};
        auto p = source.create({"p", 8});
        for (unsigned i = 0; i < 3; ++i) source.memory().reserve_page(p, VirtualPage{i});
        ASSERT_TRUE(source.memory().read(p, VirtualAddress{9}).physical);
        ASSERT_TRUE(source.memory().read(p, VirtualAddress{265}).physical);
        saved = StateCodec::capture(source);
        source.reset();
    }
    auto restored = StateCodec::restore(saved);
    auto& m = restored->memory();
    EXPECT_EQ(m.write(ProcessId{1}, VirtualAddress{9}).physical, PhysicalAddress{9});
    EXPECT_EQ(m.references().back().tlb, TlbOutcome::Hit);
    EXPECT_TRUE(m.space(ProcessId{1}).table().at(VirtualPage{0}).dirty);
    EXPECT_FALSE(saved.memory.view.spaces.at(0).entries.at(VirtualPage{0}).dirty);
    EXPECT_EQ(m.read(ProcessId{1}, VirtualAddress{521}).frame, FrameId{1});
    EXPECT_EQ(m.performance().evictions, 1u);
    EXPECT_EQ(m.performance().write_backs, 0u);
    EXPECT_EQ(StateCodec::capture(*StateCodec::restore(saved)), saved);
}

TEST(Snapshot, PendingCommandsAndOptimalCursorResumeBeforeAndAfterEveryFault) {
    for (auto algorithm : {Fifo, Lru, Optimal}) {
        MemoryConfig cfg;
        cfg.physical_bytes = 512;
        cfg.replacement = algorithm;
        cfg.tlb_capacity = 2;
        ProcessManager os{cfg};
        auto pid = os.create({"p", 12});
        auto& m = os.memory();
        const ReferenceTrace trace{{1, pid, VirtualAddress{42}, AccessType::Write}, {2, pid, VirtualAddress{265}},
            {3, pid, VirtualAddress{42}}, {4, pid, VirtualAddress{535}}, {5, pid, VirtualAddress{265}}};
        m.prepare_trace(trace);
        for (unsigned i = 0; i < 3; ++i) m.reserve_page(pid, VirtualPage{i});
        for (const auto& r : trace) m.schedule_access(static_cast<Tick>(r.sequence), pid, r.address, r.access);
        std::vector<SimulationSnapshot> checkpoints;
        do {
            checkpoints.push_back(StateCodec::capture(os));
        } while (os.step());
        ASSERT_EQ(m.references().size(), trace.size());
        for (const auto& saved : checkpoints) {
            SCOPED_TRACE(saved.kernel.state.attempts);
            auto restored = StateCodec::restore(saved);
            ASSERT_EQ(StateCodec::capture(*restored), saved);
            restored->run();
            restored->memory().finish_trace();
            ASSERT_EQ(StateCodec::capture(*restored), checkpoints.back());
        }
    }
}

TEST(Snapshot, InvalidRequestsLeaveStateUntouchedAndUnknownPidIsDiagnosed) {
    ProcessManager os;
    auto& m = os.memory();
    const auto before = StateCodec::capture(os);
    EXPECT_THROW(m.schedule_access(-1, ProcessId{1}, VirtualAddress{}, AccessType::Read), std::invalid_argument);
    EXPECT_THROW(m.schedule_access(1, ProcessId{}, VirtualAddress{}, AccessType::Read), std::invalid_argument);
    EXPECT_EQ(before, StateCodec::capture(os));
    m.schedule_access(3, ProcessId{7}, VirtualAddress{4}, AccessType::Read);
    resume_equal(os);
    ASSERT_EQ(m.faults().size(), 1u);
    EXPECT_EQ(m.faults().front().reason, TranslationStatus::InvalidSpace);
}

TEST(Snapshot, RejectsInconsistentImagesBeforeRestoration) {
    MemoryConfig cfg;
    cfg.tlb_capacity = 1;
    cfg.replacement = Lru;
    ProcessManager os{cfg};
    auto p = os.create({"p", 5});
    auto q = os.create({"q", 5});
    auto& m = os.memory();
    m.reserve_page(p, VirtualPage{0});
    ASSERT_TRUE(m.read(p, VirtualAddress{9}).physical);
    os.pause_at(1);
    os.run();
    const auto good = StateCodec::capture(os);
    auto reject = [&](auto edit) {
        auto bad = good;
        edit(bad);
        EXPECT_THROW((void)StateCodec::restore(bad), std::invalid_argument);
    };
    reject([](auto& s) { ++s.schema; });
    reject([](auto& s) { ++s.kernel.state.now; });
    reject([](auto& s) { s.kernel.last_issued = 0; });
    reject([](auto& s) { ++s.next_pid; });
    reject([&](auto& s) { s.ready.push_back(q); });
    reject([&](auto& s) { s.processes.at(q).state = ProcessState::Running; });
    reject([](auto& s) { s.cpu.pending = 0; });
    reject([](auto& s) { s.memory.view.translations[0].frame = FrameId{9}; });
    reject([](auto& s) { s.memory.view.spaces[0].entries.at(VirtualPage{0}).frame = FrameId{9}; });
    reject([](auto& s) { s.memory.replacement.ages.clear(); });
    reject([](auto& s) { ++s.memory.view.performance.tlb.hits; });
    EXPECT_EQ(StateCodec::capture(os), good);
}
} // namespace
} // namespace kernelx
