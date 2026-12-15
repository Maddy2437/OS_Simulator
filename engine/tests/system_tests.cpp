#include "debugger/DebuggerController.hpp"
#include "scheduler/Simulation.hpp"
#include <gtest/gtest.h>

namespace kernelx {
namespace {
using enum SchedulingAlgorithm;
TEST(System, ArrivalBetweenSwitchAndDispatchCanRedirectWithoutDoubleCharge) {
    for (auto algorithm : {Srtf, PreemptivePriority}) {
        ProcessManager os{Scheduler{algorithm}, 2};
        os.create({"first", 1, 0});
        const auto slow = os.create({"slow", 8, 3});
        os.pause_at(2);
        os.run();
        ASSERT_EQ(os.cpu().target(), slow);
        // Inserted after the completion was queued but before it can queue dispatch.
        const auto urgent = os.create({"urgent", 1, 1}, 3);
        os.resume();
        ASSERT_EQ(os.cpu().slices().size(), 3u);
        EXPECT_EQ(os.cpu().slices()[1], (CpuSlice{urgent, 3, 4, 0, 1}));
        EXPECT_EQ(os.get(slow).first_dispatch, 6);
        EXPECT_EQ(gantt_chart(os).switches, 2u);
        EXPECT_EQ(os.kernel().now(), 14);
    }
}

TEST(System, CannotReplaceRunningProgramAtPendingRoundRobinDeadline) {
    ProcessManager os{Scheduler{RoundRobin, 2}};
    const auto p = os.create({"first", 4});
    const auto q = os.create({"second", 1}, 2);
    os.pause_at(2);
    os.run();
    ASSERT_EQ(os.cpu().running(), p);
    EXPECT_THROW(os.exec(p, {"jump queue", 5}), std::logic_error);
    os.resume();
    EXPECT_EQ(os.get(q).first_dispatch, 2);
    EXPECT_EQ(os.kernel().now(), 5);
}

TEST(System, TwoIoWaitsResumeSamePcAndReleaseAllResources) {
    ProcessManager os{Scheduler{Fcfs}};
    const auto pid = os.create({"interactive", 4});
    os.pause_at(1);
    os.run();
    os.block(pid, 2);
    os.pause_at(4);
    os.resume();
    ASSERT_EQ(os.get(pid).pc, 2);
    ASSERT_EQ(os.cpu().running(), pid);
    os.block(pid, 3);
    const auto paused = StateCodec::capture(os);
    auto restored = StateCodec::restore(paused);
    os.resume();
    restored->resume();
    EXPECT_EQ(StateCodec::capture(os), StateCodec::capture(*restored));
    const auto m = measure(os, gantt_chart(os));
    EXPECT_EQ(m.elapsed, 9);
    EXPECT_EQ(m.idle, 5);
    EXPECT_EQ(m.processes.at(0).blocked, 5);
    EXPECT_EQ(m.processes.at(0).waiting, 0);
    EXPECT_FALSE(os.memory().has_space(pid));
}

TEST(System, SixHandWorkedSchedulesIncludeIdleAndPaidHandoffs) {
    struct Example {
        SchedulingAlgorithm algorithm;
        std::string ticks; // dot is idle, dash is a switch
        std::array<int, 3> completion, wait, response;
    };
    const Example examples[] = {
        {Fcfs, "..1111-22-3", {6, 9, 11}, {0, 4, 7}, {0, 4, 7}},
        {Sjf, "..1111-3-22", {6, 11, 8}, {0, 6, 4}, {0, 6, 4}},
        {Srtf, "..1-3-22-111", {12, 8, 5}, {6, 3, 1}, {0, 3, 1}},
        {RoundRobin, "..11-22-3-11", {12, 7, 9}, {6, 2, 5}, {0, 2, 5}},
        {Priority, "..1111-22-3", {6, 9, 11}, {0, 4, 7}, {0, 4, 7}},
        {PreemptivePriority, "..1-22-3-111", {12, 6, 8}, {6, 1, 4}, {0, 1, 4}},
    };
    const Workload jobs{{2, 4, 3}, {3, 2, 1}, {3, 1, 2}};
    for (const auto& e : examples) {
        SCOPED_TRACE(e.ticks);
        auto result = simulate(jobs, e.algorithm, {2, 1});
        const auto& m = result.metrics;
        std::string timeline;
        for (const auto& s : result.chart.segments) {
            ASSERT_EQ(s.start, static_cast<Tick>(timeline.size()));
            ASSERT_GT(s.end, s.start);
            timeline.append(static_cast<std::size_t>(s.end - s.start),
                            s.pid                         ? static_cast<char>('0' + number(*s.pid))
                            : s.type == SegmentType::Idle ? '.'
                                                          : '-');
        }
        EXPECT_EQ(timeline, e.ticks);
        ASSERT_EQ(m.processes.size(), 3u);
        for (std::size_t i = 0; i < jobs.size(); ++i) {
            EXPECT_EQ(m.processes[i].completion, e.completion[i]);
            EXPECT_EQ(m.processes[i].turnaround, e.completion[i] - jobs[i].arrival);
            EXPECT_EQ(m.processes[i].waiting, e.wait[i]);
            EXPECT_EQ(m.processes[i].response, e.response[i]);
        }
        EXPECT_EQ(m.cpu, 7);
        EXPECT_EQ(m.idle, 2);
        EXPECT_EQ(m.switches, e.ticks.size() - 9);
        EXPECT_EQ(m.switching, static_cast<Tick>(m.switches));
        EXPECT_DOUBLE_EQ(m.utilization, 700.0 / static_cast<double>(e.ticks.size()));
        EXPECT_DOUBLE_EQ(m.throughput, 3.0 / static_cast<double>(e.ticks.size()));
    }
}

TEST(System, CrossProcessEvictionIoPreemptionAndReplayAtEveryBoundary) {
    MemoryConfig cfg;
    cfg.physical_bytes = cfg.page_size;
    cfg.tlb_capacity = 2;
    cfg.replacement = ReplacementAlgorithm::Lru;
    ProcessManager native{Scheduler{RoundRobin, 2}, 1, cfg};
    const auto a = native.create({"reader", 5, 1, 0, IoPlan{2, 4}});
    const auto b = native.create({"writer", 5}, 1);
    auto& vm = native.memory();
    for (auto pid : {a, b})
        vm.reserve_page(pid, VirtualPage{0});
    vm.schedule_access(1, a, VirtualAddress{255}, AccessType::Write);
    vm.schedule_access(2, a, VirtualAddress{0}, AccessType::Read);
    vm.schedule_access(4, b, VirtualAddress{255}, AccessType::Read);
    vm.schedule_access(7, a, VirtualAddress{1}, AccessType::Read);
    DebuggerController d{native, "io", 7};
    const auto main = d.active_branch();
    std::vector<SnapshotId> ids;
    while (native.step()) {
        ASSERT_TRUE(d.step_forward());
        const auto state = StateCodec::capture(native);
        ASSERT_EQ(StateCodec::capture(d.simulation()), state);
        const auto restored = StateCodec::restore(state);
        ASSERT_EQ(StateCodec::capture(*restored), state);
        if (native.kernel().now() == 4) {
            EXPECT_EQ(native.cpu().running(), b);
            EXPECT_EQ(native.get(a).state, ProcessState::Blocked);
            ASSERT_EQ(vm.tlb().size(), 1u);
            EXPECT_EQ(vm.tlb().entries().front().page, (FrameOwner{b, VirtualPage{0}}));
            EXPECT_FALSE(vm.space(a).table().at(VirtualPage{0}).present());
            EXPECT_EQ(vm.performance().write_backs, 1u);
        }
        if (ids.empty() || native.kernel().now() != d.snapshots().get(ids.back()).state.kernel.state.now)
            ids.push_back(d.checkpoint());
    }
    const auto final = StateCodec::capture(native);
    const auto history = d.history().entries();
    const auto m = vm.performance();
    EXPECT_EQ(m.page_faults, 3u);
    EXPECT_EQ(m.tlb.hits, 1u);
    EXPECT_EQ(m.evictions, 2u);
    EXPECT_EQ(m.write_backs, 1u);
    EXPECT_EQ(m.occupied_frames, 0u);
    EXPECT_EQ(vm.tlb().size(), 0u);
    EXPECT_TRUE(native.ready().empty());
    EXPECT_FALSE(native.cpu().running());
    EXPECT_EQ(measure(native, gantt_chart(native)).processes.front().blocked, 4);
    for (auto id : ids) {
        d.restore(id);
        EXPECT_EQ(StateCodec::capture(d.simulation()), d.snapshots().get(id).state);
        d.run();
        ASSERT_EQ(StateCodec::capture(d.simulation()), final);
        EXPECT_EQ(d.history().entries(), history);
    }
    d.seek_time(4);
    const auto at4 = StateCodec::capture(d.simulation());
    ASSERT_TRUE(d.step_backward());
    ASSERT_TRUE(d.step_forward());
    EXPECT_EQ(StateCodec::capture(d.simulation()), at4);
    d.branch("changed", AddJob{{"extra", 1}});
    d.run();
    EXPECT_EQ(d.simulation().table().size(), 3u);
    d.select_branch(main);
    EXPECT_EQ(StateCodec::capture(d.simulation()), final);
    EXPECT_EQ(d.history().entries(), history);
    native.reset();
    EXPECT_EQ(native.kernel().now(), 0);
    EXPECT_EQ(native.memory().performance().page_faults, 0u);
    EXPECT_EQ(native.create({"again", 1}), ProcessId{1});
}
} // namespace
} // namespace kernelx
