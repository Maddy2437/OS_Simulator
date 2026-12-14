#include "process/ProcessManager.hpp"
#include "scheduler/Simulation.hpp"
#include <gtest/gtest.h>
#include <limits>

namespace kernelx {
namespace {
using enum SchedulingAlgorithm;
using enum SegmentType;

TEST(SchedulingComparison, ScenarioAHasIndependentExpectedSequencesAndMetrics) {
    struct Expected {
        SchedulingAlgorithm algorithm;
        std::vector<int> order;
        std::vector<Tick> ends;
        double waiting, turnaround, response;
        std::size_t switches;
    };
    const std::vector<Expected> expected{
        {Fcfs, {1, 2, 3, 4}, {5, 8, 16, 18}, 5.75, 10.25, 5.75, 3},
        {Sjf, {1, 4, 2, 3}, {5, 7, 10, 18}, 4, 8.5, 4, 3},
        {Srtf, {1, 2, 4, 1, 3}, {1, 4, 6, 10, 18}, 3.5, 8, 2.25, 4},
        {RoundRobin, {1, 2, 3, 1, 4, 2, 3, 1, 3, 3}, {2, 4, 6, 8, 10, 11, 13, 14, 16, 18},
            7.25, 11.75, 2, 8},
        {Priority, {1, 2, 3, 4}, {5, 8, 16, 18}, 5.75, 10.25, 5.75, 3},
        {PreemptivePriority, {1, 2, 3, 1, 4}, {1, 4, 12, 16, 18}, 6.5, 11, 3.75, 4}
    };
    const auto results = compare(scenario('A'));
    ASSERT_EQ(results.size(), expected.size());
    for (std::size_t i = 0; i < results.size(); ++i) {
        const auto& [algorithm, order, ends, wt, tat, rt, switches] = expected[i];
        const auto& r = results[i];
        SCOPED_TRACE(to_string(algorithm));
        EXPECT_EQ(r.algorithm, algorithm);
        ASSERT_EQ(r.chart.segments.size(), order.size());
        for (std::size_t j = 0; j < order.size(); ++j) {
            const auto& segment = r.chart.segments[j];
            EXPECT_EQ(segment.pid, ProcessId{order[j]});
            EXPECT_EQ(segment.start, j ? ends[j - 1] : 0);
            EXPECT_EQ(segment.end, ends[j]);
        }
        EXPECT_DOUBLE_EQ(r.metrics.average_waiting, wt);
        EXPECT_DOUBLE_EQ(r.metrics.average_turnaround, tat);
        EXPECT_DOUBLE_EQ(r.metrics.average_response, rt);
        EXPECT_DOUBLE_EQ(r.metrics.utilization, 100);
        EXPECT_DOUBLE_EQ(r.metrics.throughput, 4.0 / 18);
        EXPECT_EQ(r.metrics.switches, switches);
        EXPECT_EQ(r.metrics.elapsed, 18);
    }
}

TEST(SchedulingComparison, EachRunOwnsItsInputStateAndOutputs) {
    const auto original = scenario('F');
    auto jobs = original;
    auto results = compare(jobs, {3, 2});
    ASSERT_EQ(results.size(), 6u);
    EXPECT_EQ(original, jobs);
    for (auto& r : results) {
        EXPECT_EQ(r, simulate(original, r.algorithm, {3, 2}));
        EXPECT_EQ(r.history.front().sequence(), 1u);
        EXPECT_EQ(r.metrics.processes.front().pid, ProcessId{1});
        r.metrics.processes.clear();
        r.chart.segments.clear();
        r.history.clear();
    }
    EXPECT_EQ(jobs, original);
}

TEST(SchedulingComparison, RepeatEntireHistoryForEveryScenarioAndPolicy) {
    for (char name : std::string_view{"ABCDEF"}) {
        for (Tick cost : {0, 2}) {
            SCOPED_TRACE(name);
            const auto jobs = scenario(name);
            const auto expected = compare(jobs, {2, cost});
            for (int trial = 0; trial < 4; ++trial) EXPECT_EQ(compare(jobs, {2, cost}), expected);
            for (const auto& r : expected) {
                SCOPED_TRACE(to_string(r.algorithm));
                const auto& m = r.metrics;
                EXPECT_EQ(m.completed, jobs.size());
                EXPECT_EQ(m.cpu + m.idle + m.switching, m.elapsed);
                EXPECT_EQ(m.switching, cost * static_cast<Tick>(m.switches));
                EXPECT_EQ(r.history.back().timestamp(), m.elapsed);
                Tick cursor = 0;
                std::vector<Tick> execution(jobs.size());
                std::vector<std::pair<Tick, ProcessId>> cpu, dispatches;
                for (const auto& s : r.chart.segments) {
                    EXPECT_EQ(s.start, cursor);
                    EXPECT_GT(s.end, s.start);
                    cursor = s.end;
                    if (s.type == ProcessExecution) {
                        cpu.emplace_back(s.start, s.pid.value());
                        execution.at(static_cast<std::size_t>(number(*s.pid) - 1)) += s.end - s.start;
                    } else {
                        EXPECT_FALSE(s.pid);
                    }
                }
                EXPECT_EQ(cursor, m.elapsed);
                Tick previous = 0;
                for (const auto& event : r.history) {
                    EXPECT_GE(event.timestamp(), previous);
                    previous = event.timestamp();
                    if (auto d = std::get_if<CpuDispatch>(&event.payload())) {
                        dispatches.emplace_back(previous, d->pid);
                    }
                }
                EXPECT_EQ(cpu, dispatches);
                for (std::size_t i = 0; i < jobs.size(); ++i) {
                    EXPECT_EQ(execution[i], jobs[i].burst);
                    EXPECT_EQ(m.processes[i].arrival, jobs[i].arrival);
                    EXPECT_EQ(m.processes[i].cpu, jobs[i].burst);
                    EXPECT_EQ(m.processes[i].blocked, jobs[i].io ? jobs[i].io->duration : 0);
                }
            }
        }
    }
}

TEST(SchedulingTimeline, BetterArrivalDuringSwitchRedirectsWithoutDoubleCharge) {
    for (auto algorithm : {Srtf, PreemptivePriority}) {
        for (Tick arrival : {2, 4}) {
            auto r = simulate({{0, 1, 0}, {0, 10, 5}, {arrival, 2, 1}}, algorithm, {2, 3});
            const ProcessId a{1}, b{2}, c{3};
            EXPECT_EQ(r.chart.segments, (std::vector<GanttSegment>{
                {0, 1, ProcessExecution, a}, {1, 4, ContextSwitch, {}, a, b},
                {4, 6, ProcessExecution, c}, {6, 9, ContextSwitch, {}, c, b},
                {9, 19, ProcessExecution, b}}));
            EXPECT_EQ(r.metrics.switches, 2u);
            EXPECT_EQ(r.metrics.switching, 6);
            EXPECT_EQ(r.metrics.processes.at(1).response, 9);
            EXPECT_EQ(r.decisions.at(2).action, Action::Redirect);
            EXPECT_EQ(r.decisions.at(2).at, 4);
            EXPECT_EQ(r.decisions.at(2).pid, c);
            EXPECT_EQ(r.decisions.at(2).other, b);
        }
    }
}

TEST(SchedulingTimeline, NonPreemptiveReservationSurvivesHigherRankedArrival) {
    for (auto a : {Fcfs, Sjf, Priority}) {
        auto r = simulate({{0, 1, 0}, {0, 5, 4}, {2, 1, 1}}, a, {2, 3});
        EXPECT_EQ(r.chart.segments.at(2), (GanttSegment{4, 9, ProcessExecution, ProcessId{2}}));
        EXPECT_EQ(r.metrics.elapsed, 13);
        EXPECT_EQ(r.metrics.processes.at(2).waiting, 10);
    }
}

TEST(SchedulingTimeline, LongOverheadWhileIoRunsAndPartialSnapshot) {
    ProcessManager os{Scheduler{Fcfs}, 6};
    os.create({"a", 2, 0, 0, IoPlan{1, 5}});
    os.create({"b", 1});
    os.pause_at(4);
    os.run();
    auto partial = measure(os, gantt_chart(os));
    EXPECT_EQ(partial.elapsed, 4);
    EXPECT_EQ(partial.cpu, 1);
    EXPECT_EQ(partial.switching, 3);
    EXPECT_EQ(partial.switches, 0u);
    EXPECT_EQ(partial.processes[0].blocked, 3);
    EXPECT_EQ(partial.processes[1].waiting, 4);
    EXPECT_FALSE(partial.processes[1].response);
    EXPECT_FALSE(partial.processes[0].turnaround);
    EXPECT_DOUBLE_EQ(partial.average_response, 0);
    EXPECT_DOUBLE_EQ(partial.utilization, 25);
    os.resume();
    const auto m = measure(os, gantt_chart(os));
    EXPECT_EQ(m.cpu, 3);
    EXPECT_EQ(m.switching, 12);
    EXPECT_EQ(m.elapsed, 15);
    EXPECT_EQ(m.processes[0].waiting, 8);
    EXPECT_EQ(m.processes[0].blocked, 5);
    EXPECT_DOUBLE_EQ(m.utilization, 20);
}

TEST(SchedulingTimeline, IncompleteJobsDoNotDistortCompletedAverages) {
    ProcessManager os{Scheduler{Fcfs}};
    os.create({"done", 2});
    os.create({"running", 10});
    os.create({"future", 3}, 8);
    os.pause_at(5);
    os.run();
    const auto m = measure(os, gantt_chart(os));
    EXPECT_EQ(m.completed, 1u);
    EXPECT_DOUBLE_EQ(m.average_waiting, 0);
    EXPECT_DOUBLE_EQ(m.average_turnaround, 2);
    EXPECT_DOUBLE_EQ(m.average_response, 0);
    EXPECT_DOUBLE_EQ(m.throughput, 0.2);
    EXPECT_EQ(m.processes[1].cpu, 3);
    EXPECT_EQ(m.processes[1].response, 2);
    EXPECT_FALSE(m.processes[1].completion);
    EXPECT_FALSE(m.processes[2].response);
    EXPECT_EQ(m.processes[2].waiting, 0);
}

TEST(SchedulingTimeline, RejectsNoncontiguousOrEmptyIntervals) {
    ProcessManager os{Scheduler{Fcfs}};
    os.create({"a", 5});
    os.run();
    for (Tick start : {1, 3, 5}) {
        GanttChart chart{{{0, 2, ProcessExecution, ProcessId{1}}, {start, 5, ProcessExecution, ProcessId{1}}}};
        EXPECT_THROW((void)measure(os, chart), std::logic_error);
    }
}

TEST(SchedulingComparison, ResetStepAndBatchModesReproduceAllRecords) {
    for (const auto policy : algorithms) {
        SCOPED_TRACE(to_string(policy));
        ProcessManager os{Scheduler{policy, 2}, 1};
        const auto reference = simulate(scenario('F'), policy, {2, 1});
        for (auto limit : {1u, 7u}) {
            os.reset();
            ASSERT_TRUE(os.scheduler()->decisions().empty());
            for (auto job : scenario('F')) os.create({"job", job.burst, job.priority, 0, job.io}, job.arrival);
            while (os.run_for(limit)) {
                std::size_t owners = 0;
                for (const auto& [pid, pcb] : os.table().entries()) {
                    EXPECT_EQ(os.ready().contains(pid), pcb.state == ProcessState::Ready);
                    EXPECT_EQ(os.cpu().running() == pid, pcb.state == ProcessState::Running);
                    if (pcb.state == ProcessState::Running) ++owners;
                }
                EXPECT_LE(owners, 1u);
                EXPECT_FALSE(os.cpu().running() && os.cpu().target());
                EXPECT_EQ(measure(os, gantt_chart(os)).elapsed, os.kernel().now());
            }
            EXPECT_EQ(os.kernel().history(), reference.history);
            EXPECT_EQ(os.scheduler()->decisions(), reference.decisions);
            EXPECT_EQ(gantt_chart(os), reference.chart);
            EXPECT_EQ(measure(os, gantt_chart(os)), reference.metrics);
            for (std::size_t i = 0; i < os.kernel().log().size(); ++i) {
                EXPECT_EQ(os.kernel().log().at(i).outcome, EventOutcome::Handled);
            }
        }
    }
}

TEST(SchedulingTimeline, KillingAnExpiredOwnerBeforeRequeueLeavesNoStaleTimer) {
    ProcessManager os{Scheduler{RoundRobin, 2}};
    auto owner = os.create({"a", 6});
    auto next = os.create({"b", 1});
    while (auto event = os.step()) {
        if (std::holds_alternative<QuantumExpired>(event->payload())) break;
    }
    ASSERT_EQ(os.kernel().now(), 2);
    os.terminate(owner);
    os.run();
    EXPECT_EQ(os.get(next).completion, 3);
    auto m = measure(os, gantt_chart(os));
    EXPECT_EQ(m.completed, 1u);
    EXPECT_EQ(m.cpu, 3);
    EXPECT_FALSE(m.processes.front().completion);
}

TEST(SchedulingTimeline, ExecReplacesOldQuantumAndReconsidersPriority) {
    ProcessManager rr{Scheduler{RoundRobin, 3}};
    auto a = rr.create({"a", 5});
    rr.create({"b", 1});
    rr.pause_at(1);
    rr.run();
    rr.exec(a, {"replacement", 4});
    rr.resume();
    EXPECT_EQ(rr.get(ProcessId{2}).first_dispatch, 4);
    EXPECT_EQ(rr.get(a).cpu_time, 5);
    EXPECT_EQ(measure(rr, gantt_chart(rr)).elapsed, 6);

    ProcessManager ranked{Scheduler{PreemptivePriority}};
    auto first = ranked.create({"first", 7, -1});
    auto second = ranked.create({"second", 1, 0});
    ranked.pause_at(2);
    ranked.run();
    ranked.exec(first, {"lower priority", 2, 3});
    ranked.resume();
    EXPECT_EQ(ranked.get(second).first_dispatch, 2);
    EXPECT_EQ(ranked.get(first).completion, 5);
    EXPECT_EQ(measure(ranked, gantt_chart(ranked)).cpu, 5);
}

TEST(SchedulingLimits, ZeroDurationAndNoJobsAreSafe) {
    for (const auto& r : compare({})) {
        EXPECT_EQ(r.metrics, SchedulingMetrics{});
        EXPECT_TRUE(r.history.empty());
        EXPECT_TRUE(r.chart.segments.empty());
        EXPECT_TRUE(r.decisions.empty());
    }
    ProcessManager os{Scheduler{Srtf}};
    os.create({"future", 1}, 9);
    const auto m = measure(os, gantt_chart(os));
    EXPECT_DOUBLE_EQ(m.throughput, 0);
    EXPECT_DOUBLE_EQ(m.utilization, 0);
    EXPECT_FALSE(m.processes.front().completion);
}

TEST(SchedulingLimits, InvalidInputsAndUnboundedTraceRequestsFailExplicitly) {
    EXPECT_THROW((void)simulate({{-1, 1}}, Sjf), std::invalid_argument);
    EXPECT_THROW((void)simulate({{0, 0}}, Sjf), std::invalid_argument);
    EXPECT_THROW((void)simulate({{0, 4, 1, IoPlan{4, 1}}}, Fcfs), std::invalid_argument);
    EXPECT_THROW((void)compare({}, {2, -1}), std::invalid_argument);
    EXPECT_THROW((void)scenario('Z'), std::invalid_argument);
    EXPECT_THROW((void)simulate({{0, 999999999}}, RoundRobin, {1, 0, 100}), std::length_error);
    EXPECT_THROW((void)simulate({{1, std::numeric_limits<Tick>::max()}}, Fcfs), std::overflow_error);
}

TEST(SchedulingLimits, LargeBurstsJumpBetweenEventsWithoutTickIteration) {
    constexpr auto max = std::numeric_limits<Tick>::max();
    auto r = simulate({{0, max - 2}, {2, 1}}, Srtf, {2, 0, 50});
    EXPECT_EQ(r.metrics.elapsed, max - 1);
    EXPECT_EQ(r.metrics.cpu, max - 1);
    EXPECT_EQ(r.metrics.processes[0].waiting, 1);
    EXPECT_EQ(r.metrics.processes[1].completion, 3);
    EXPECT_LT(r.history.size(), 50u);
}

TEST(SchedulingLimits, ThousandsOfEqualJobsRunInOrder) {
    constexpr std::size_t count = 2048;
    auto r = simulate(Workload(count, Job{4, 1, 1}), Fcfs);
    EXPECT_EQ(r.metrics.completed, count);
    EXPECT_EQ(r.metrics.elapsed, 2052);
    EXPECT_DOUBLE_EQ(r.metrics.average_waiting, 1023.5);
    EXPECT_EQ(r.metrics.switches, count - 1);
    for (std::size_t i = 0; i < count; ++i) {
        EXPECT_EQ(r.metrics.processes[i].completion, static_cast<Tick>(5 + i));
    }
}
} // namespace
} // namespace kernelx
