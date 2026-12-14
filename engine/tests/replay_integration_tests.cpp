#include "debugger/DebuggerController.hpp"
#include "scheduler/Simulation.hpp"
#include <gtest/gtest.h>

namespace kernelx {
namespace {
TEST(ReplayIntegration, NativeSingleStepsAndDebuggerAgreeAtEveryBoundary) {
    for (auto algorithm : algorithms) {
        ProcessManager native{Scheduler{algorithm, 2}, 1};
        for (const auto& job : scenario('F')) native.create({"job", job.burst, job.priority, 0, job.io}, job.arrival);
        DebuggerController debugger{native, "baseline", 5};
        while (native.step()) {
            ASSERT_TRUE(debugger.step_forward());
            ASSERT_EQ(StateCodec::capture(native), StateCodec::capture(debugger.simulation()));
            ASSERT_EQ(gantt_chart(native), gantt_chart(debugger.simulation()));
        }
        debugger.beginning();
        debugger.run();
        EXPECT_EQ(StateCodec::capture(debugger.simulation()), StateCodec::capture(native));
    }
}

TEST(ReplayIntegration, LongMemoryHistoryMatchesNativeAndSurvivesRandomSeeks) {
    MemoryConfig cfg;
    cfg.physical_bytes = 3 * cfg.page_size;
    cfg.tlb_capacity = 2;
    cfg.replacement = ReplacementAlgorithm::Lru;
    ProcessManager native{cfg};
    auto& memory = native.memory();
    const auto p = native.create({"requester", 300});
    for (unsigned i = 0; i < 7; ++i) memory.reserve_page(p, VirtualPage{i});
    for (unsigned i = 0; i < 210; ++i) {
        memory.schedule_access(i, p, VirtualAddress{(i % 7) * 256 + 42},
                               i % 2 ? AccessType::Read : AccessType::Write);
    }
    DebuggerController d{native, "memory", 31};
    d.run();
    native.run();
    const auto final = StateCodec::capture(native);
    ASSERT_EQ(final.memory.view.performance.page_faults, 210u);
    ASSERT_EQ(final.memory.view.performance.evictions, 207u);
    ASSERT_EQ(final.memory.view.performance.write_backs, 104u);
    ASSERT_GT(final.memory.details.size(), 2048u);
    ASSERT_EQ(StateCodec::capture(d.simulation()), final);
    for (std::size_t index : {1023u, 32u, 2048u, 1024u, 31u, 1025u, 2047u, 0u}) {
        d.seek(EventPosition{index});
        const auto checkpoint = d.checkpoint();
        EXPECT_EQ(d.snapshots().get(checkpoint).state, StateCodec::capture(d.simulation()));
        d.run();
        EXPECT_EQ(StateCodec::capture(d.simulation()), final);
    }
}

TEST(ReplayIntegration, FaultDuringReplayLeavesLastSuccessfulPositionAvailable) {
    MemoryConfig cfg;
    cfg.replacement = ReplacementAlgorithm::Optimal;
    ProcessManager native{cfg};
    auto pid = native.create({"p", 3});
    native.memory().prepare_trace({{1, pid, VirtualAddress{9}, AccessType::Read}});
    native.memory().schedule_access(1, pid, VirtualAddress{10}, AccessType::Read);
    DebuggerController d{native};
    d.run_until_time(0);
    const auto before = StateCodec::capture(d.simulation());
    const auto history = d.history().entries();
    EXPECT_THROW(d.step_forward(), std::invalid_argument);
    EXPECT_EQ(StateCodec::capture(d.simulation()), before);
    EXPECT_EQ(d.history().entries(), history);
    d.beginning();
    d.latest();
    EXPECT_EQ(StateCodec::capture(d.simulation()), before);
}

TEST(ReplayIntegration, StandaloneManagerAndCancellationRestoreTheNextIssuedId) {
    ProcessManager source;
    SnapshotManager saved{"manual"};
    auto pid = source.create({"cancel", 1}, 100);
    source.terminate(pid);
    const auto id = saved.create(source);
    auto copy = StateCodec::restore(saved.get(id).state);
    const auto old = saved.get(id).state.kernel.last_issued;
    EXPECT_EQ(copy->create({"added", 1}), ProcessId{2});
    copy->run();
    EXPECT_EQ(copy->kernel().history().at(2).sequence(), old + 1);
    EXPECT_EQ(copy->kernel().now(), 1);
    EXPECT_EQ(source.kernel().now(), 0);
    EXPECT_EQ(source.kernel().pending(), 2u);
    EXPECT_EQ(saved.get(id).state, StateCodec::capture(source));
}
} // namespace
} // namespace kernelx
