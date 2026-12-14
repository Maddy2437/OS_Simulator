#include "process/ProcessManager.hpp"
#include "scheduler/Simulation.hpp"
#include <gtest/gtest.h>
#include <algorithm>
#include <limits>

namespace kernelx {
namespace {
using enum SchedulingAlgorithm;
constexpr int idle = 0;
constexpr int switching = -1;

// Each independently worked interval starts at the preceding end, initially zero.
void path(const SchedulingResult& result, std::initializer_list<std::pair<int, Tick>> expected) {
    const auto& segments = result.chart.segments;
    ASSERT_EQ(segments.size(), expected.size());
    Tick cursor = 0;
    std::size_t i = 0;
    for (const auto& [pid, end] : expected) {
        SCOPED_TRACE(i);
        const auto& segment = segments.at(i++);
        EXPECT_EQ(segment.start, cursor);
        EXPECT_EQ(segment.end, end);
        EXPECT_GT(segment.end, segment.start);
        if (pid > 0) {
            EXPECT_EQ(segment.type, SegmentType::ProcessExecution);
            EXPECT_EQ(segment.pid, ProcessId{pid});
        } else {
            EXPECT_FALSE(segment.pid);
            EXPECT_EQ(segment.type, pid == idle ? SegmentType::Idle : SegmentType::ContextSwitch);
        }
        cursor = end;
    }
    EXPECT_EQ(result.metrics.elapsed, cursor);
}

template<class Event>
std::vector<Tick> times(const SchedulingResult& r) {
    std::vector<Tick> result;
    for (const auto& e : r.history) {
        if (std::holds_alternative<Event>(e.payload())) result.push_back(e.timestamp());
    }
    return result;
}

TEST(FcfsScheduling, ArrivalBeatsPidAndEqualArrivalsKeepInputOrder) {
    auto r = simulate({{2, 1}, {0, 4}, {0, 2}}, Fcfs);
    path(r, {{2, 4}, {3, 6}, {1, 7}});
    EXPECT_EQ(r.metrics.processes[0], (ProcessMetrics{ProcessId{1}, 2, 1, 0, 4, 7, 5, 4}));
    EXPECT_EQ(r.decisions[0].criterion, Criterion::Fifo);
    EXPECT_NE(explain(r.decisions[0]).find("first"), std::string::npos);
}

TEST(FcfsScheduling, IdleBeforeFirstArrivalAndAcrossGapCostsNothing) {
    auto r = simulate(scenario('B'), Fcfs, {2, 9});
    path(r, {{idle, 3}, {1, 7}, {idle, 10}, {2, 12}});
    EXPECT_EQ(r.metrics.switches, 0u);
    EXPECT_EQ(r.metrics.idle, 6);
    EXPECT_DOUBLE_EQ(r.metrics.average_waiting, 0);
    EXPECT_DOUBLE_EQ(r.metrics.average_turnaround, 3);
    EXPECT_DOUBLE_EQ(r.metrics.utilization, 50);
    EXPECT_DOUBLE_EQ(r.metrics.throughput, 2.0 / 12);
}

TEST(FcfsScheduling, WakeupRejoinsTailAndSwitchTimeCountsAsWaiting) {
    auto r = simulate(scenario('F'), Fcfs, {2, 1});
    path(r, {{1, 2}, {switching, 3}, {2, 7}, {switching, 8}, {3, 13}, {switching, 14}, {1, 18}});
    const auto& m = r.metrics;
    EXPECT_EQ(m.processes, (std::vector<ProcessMetrics>{
        {ProcessId{1}, 0, 6, 3, 9, 18, 18, 0},
        {ProcessId{2}, 1, 4, 0, 2, 7, 6, 2},
        {ProcessId{3}, 3, 5, 0, 5, 13, 10, 5}}));
    EXPECT_DOUBLE_EQ(m.average_waiting, 16.0 / 3);
    EXPECT_DOUBLE_EQ(m.average_turnaround, 34.0 / 3);
    EXPECT_DOUBLE_EQ(m.average_response, 7.0 / 3);
    EXPECT_DOUBLE_EQ(m.utilization, 1500.0 / 18);
    EXPECT_DOUBLE_EQ(m.throughput, 3.0 / 18);
    EXPECT_EQ(m.switches, 3u);
    EXPECT_EQ(m.cpu, 15);
    EXPECT_EQ(m.switching, 3);
    EXPECT_EQ(times<ContextSwitchCompleted>(r), (std::vector<Tick>{0, 3, 8, 14}));
    EXPECT_EQ(times<CpuDispatch>(r), times<ContextSwitchCompleted>(r));
    EXPECT_EQ(r.chart.segments[1].from, ProcessId{1});
    EXPECT_EQ(r.chart.segments[1].reserved, ProcessId{2});
}

TEST(SjfScheduling, FirstChoiceIncludesAllSimultaneousArrivals) {
    path(simulate(scenario('C'), Sjf), {{2, 2}, {3, 6}, {1, 11}});
}

TEST(SjfScheduling, WaitsForOwnerAndBreaksEqualBurstsByReadyOrder) {
    auto r = simulate({{6, 2}, {3, 5}, {4, 2}, {7, 1}}, Sjf);
    path(r, {{idle, 3}, {2, 8}, {4, 9}, {3, 11}, {1, 13}});
    ASSERT_EQ(r.decisions.size(), 4u);
    EXPECT_TRUE(r.decisions[2].tied);
    EXPECT_EQ(r.decisions[2].criterion, Criterion::NextBurst);
}

TEST(SjfScheduling, UsesNextBurstBeforeAndAfterIo) {
    path(simulate({{0, 10, 0, IoPlan{1, 1}}, {0, 3}, {2, 4}}, Sjf),
         {{1, 1}, {2, 4}, {3, 8}, {1, 17}});
}

TEST(SrtfScheduling, ArrivalAtCompletionSeesRemainingJobs) {
    auto r = simulate(scenario('D'), Srtf);
    path(r, {{1, 2}, {2, 4}, {3, 5}, {1, 13}});
    EXPECT_EQ(r.metrics.processes[0], (ProcessMetrics{ProcessId{1}, 0, 10, 0, 3, 13, 13, 0}));
    EXPECT_EQ(times<CpuSliceEnded>(r), (std::vector<Tick>{4, 5, 13}));
    EXPECT_EQ(r.decisions.at(1), (Decision{2, Srtf, Action::Preempt, Criterion::RemainingBurst,
                                           ProcessId{2}, 2, false, ProcessId{1}, 8}));
    EXPECT_NE(explain(r.decisions.at(1)).find("2 < 8"), std::string::npos);
}

TEST(SrtfScheduling, MultipleInterruptionsPreserveActualProgress) {
    auto r = simulate({{3, 12}, {5, 6}, {6, 1}, {8, 2}}, Srtf);
    path(r, {{idle, 3}, {1, 5}, {2, 6}, {3, 7}, {2, 8}, {4, 10}, {2, 14}, {1, 24}});
    EXPECT_EQ(r.metrics.cpu, 21);
    EXPECT_EQ(r.metrics.processes[1].cpu, 6);
    EXPECT_EQ(r.metrics.processes[1].waiting, 3);
    EXPECT_EQ(times<CpuSliceEnded>(r), (std::vector<Tick>{7, 10, 14, 24}));
}

TEST(SrtfScheduling, ExactRemainingTieKeepsOwner) {
    auto r = simulate({{0, 5}, {2, 3}}, Srtf, {2, 1});
    path(r, {{1, 5}, {switching, 6}, {2, 9}});
    EXPECT_EQ(r.decisions.at(1).action, Action::Continue);
    EXPECT_TRUE(r.decisions.at(1).tied);
    EXPECT_EQ(r.decisions.at(1).value, 3);
}

TEST(SrtfScheduling, IoWakeupCanInterruptAndIoDeadlineSurvivesPreemption) {
    auto r = simulate({{0, 6, 0, IoPlan{4, 2}}, {1, 1}, {2, 9}}, Srtf);
    path(r, {{1, 1}, {2, 2}, {1, 5}, {3, 7}, {1, 9}, {3, 16}});
    EXPECT_EQ(times<IoRequest>(r), (std::vector<Tick>{5}));
    EXPECT_EQ(times<IoCompleted>(r), (std::vector<Tick>{7}));
    EXPECT_EQ(r.metrics.processes[0].blocked, 2);
    EXPECT_EQ(r.metrics.processes[0].waiting, 1);
}

TEST(RoundRobinScheduling, ScenarioEArrivalsAtExpiryPrecedeOldOwner) {
    auto r = simulate(scenario('E'), RoundRobin, {2});
    path(r, {{1, 2}, {2, 4}, {3, 6}, {1, 8}, {2, 10}, {3, 11}, {1, 13}, {2, 14}, {1, 15}});
    EXPECT_EQ(times<QuantumExpired>(r), (std::vector<Tick>{2, 4, 6, 8, 10, 13}));
    EXPECT_EQ(r.decisions.at(1), (Decision{2, RoundRobin, Action::Requeue, Criterion::Quantum,
                                           ProcessId{1}, 2}));
    EXPECT_EQ(r.metrics.switches, 8u);
    EXPECT_DOUBLE_EQ(r.metrics.average_waiting, 22.0 / 3);
    EXPECT_DOUBLE_EQ(r.metrics.average_turnaround, 37.0 / 3);
    EXPECT_DOUBLE_EQ(r.metrics.average_response, 1);
}

TEST(RoundRobinScheduling, ShortAndExactBurstsCompleteWithoutTimers) {
    for (const Tick q : {2, 4, 8}) {
        auto r = simulate({{0, q - 1}, {0, q}}, RoundRobin, {q});
        path(r, {{1, q - 1}, {2, 2 * q - 1}});
        EXPECT_TRUE(times<QuantumExpired>(r).empty());
    }
}

TEST(RoundRobinScheduling, LoneProcessRetainsQuantumBoundariesWithoutCost) {
    auto r = simulate({{0, 9}}, RoundRobin, {4, 10});
    path(r, {{1, 4}, {1, 8}, {1, 9}});
    EXPECT_EQ(r.metrics.switches, 0u);
    EXPECT_EQ(r.metrics.switching, 0);
    EXPECT_EQ(r.metrics.processes.front().waiting, 0);
}

TEST(RoundRobinScheduling, IoBeforeOrAtQuantumAndWakeupAtExpiry) {
    auto r = simulate({{0, 3, 0, IoPlan{1, 2}}, {0, 5}, {3, 1}}, RoundRobin, {2});
    // Arrival was preloaded before the dynamically scheduled I/O completion.
    path(r, {{1, 1}, {2, 3}, {3, 4}, {1, 6}, {2, 8}, {2, 9}});
    EXPECT_EQ(times<QuantumExpired>(r), (std::vector<Tick>{3, 8}));
    auto exact = simulate({{0, 4, 0, IoPlan{2, 2}}}, RoundRobin, {2});
    path(exact, {{1, 2}, {idle, 4}, {1, 6}});
    EXPECT_TRUE(times<QuantumExpired>(exact).empty());
}

TEST(RoundRobinScheduling, ArrivalBookedAfterTimerStillJoinsBeforeExpiredOwner) {
    ProcessManager os{Scheduler{RoundRobin, 2}};
    os.create({"A", 4});
    os.pause_at(1);
    os.run();
    os.create({"B", 1}, 2);
    os.resume();
    EXPECT_EQ(os.cpu().slices(), (std::vector<CpuSlice>{
        {ProcessId{1}, 0, 2, 0, 2}, {ProcessId{2}, 2, 3, 0, 1}, {ProcessId{1}, 3, 5, 2, 4}}));
}

TEST(RoundRobinScheduling, RejectsInvalidQuantum) {
    for (Tick q : {0, -1}) EXPECT_THROW((void)simulate({{0, 1}}, RoundRobin, {q}), std::invalid_argument);
}

TEST(PriorityScheduling, SmallerSignedNumberWinsWithStableTies) {
    const Workload jobs{{0, 1, 0}, {0, 4, -2}, {0, 1, -2}, {1, 1, -2}};
    for (auto a : {Priority, PreemptivePriority}) {
        auto r = simulate(jobs, a);
        path(r, {{2, 4}, {3, 5}, {4, 6}, {1, 7}});
        EXPECT_TRUE(r.decisions.front().tied);
        EXPECT_EQ(r.decisions.front().value, -2);
        EXPECT_EQ(r.decisions.front().criterion, Criterion::Priority);
    }
}

TEST(PriorityScheduling, OnlyPreemptiveVariantInterruptsOnArrivalOrWakeup) {
    const Workload jobs{{0, 8, 9}, {1, 3, 0, IoPlan{1, 2}}};
    path(simulate(jobs, Priority), {{1, 8}, {2, 9}, {idle, 11}, {2, 13}});
    path(simulate(jobs, PreemptivePriority), {{1, 1}, {2, 2}, {1, 4}, {2, 6}, {1, 11}});
}

TEST(PriorityScheduling, FiniteStreamDelaysLowPriorityJobUntilStreamEnds) {
    Workload jobs{{0, 2, 100}};
    for (Tick i = 0; i < 100; ++i) jobs.push_back({i, 1, 1});
    for (auto a : {Priority, PreemptivePriority}) {
        auto r = simulate(jobs, a);
        EXPECT_EQ(r.metrics.processes.front().waiting, 100);
        EXPECT_EQ(r.metrics.processes.front().completion, 102);
    }
}
} // namespace
} // namespace kernelx
