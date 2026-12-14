#include "process/ProcessManager.hpp"
#include <gtest/gtest.h>
#include <algorithm>
#include <limits>
#include <set>
#include <stdexcept>

namespace kernelx {
namespace {
using S = ProcessState;

void check_invariants(const ProcessManager& os) {
    std::set<ProcessId> ready;
    std::size_t running = 0;
    for (const auto& [id, pcb] : os.table().entries()) {
        EXPECT_EQ(id, pcb.pid);
        EXPECT_EQ(pcb.pc + pcb.remaining, pcb.program.burst);
        EXPECT_GE(pcb.remaining, 0);
        EXPECT_EQ(pcb.ready_since.has_value(), pcb.state == S::Ready);
        EXPECT_EQ(pcb.completion.has_value(), pcb.state == S::Terminated);
        EXPECT_EQ(pcb.io_due.has_value() || pcb.waiting_for.has_value(), pcb.state == S::Blocked);
        EXPECT_FALSE(pcb.io_due && pcb.waiting_for);
        EXPECT_EQ(pcb.pending_wakeup.has_value(), pcb.io_due.has_value() || pcb.state == S::New);
        EXPECT_EQ(os.cpu().running() == id, pcb.state == S::Running);
        if (pcb.state == S::Running) ++running;
        if (pcb.state == S::Ready) ready.insert(id);
        for (auto index : pcb.event_indices) {
            const auto record = os.kernel().log().at(index);
            EXPECT_EQ(record.outcome, EventOutcome::Handled);
            std::visit([&](const auto& e) {
                if constexpr (requires { e.pid; }) {
                    EXPECT_EQ(number(id), static_cast<int>(e.pid));
                }
            }, record.event.payload());
        }
    }
    EXPECT_LE(running, 1u);
    if (os.cpu().target()) {
        EXPECT_FALSE(os.cpu().running());
        EXPECT_TRUE(ready.contains(*os.cpu().target()));
    }
    EXPECT_EQ(ready.size(), os.ready().size());
    for (auto id : os.ready().entries()) EXPECT_EQ(ready.erase(id), 1u);
    EXPECT_TRUE(ready.empty());
}

std::vector<Tick> times(const ProcessManager& os, ProcessKind kind) {
    std::vector<Tick> result;
    for (const auto& event : os.kernel().history()) {
        const auto* item = std::get_if<ProcessEvent>(&event.payload());
        if (item && item->kind == kind) result.push_back(event.timestamp());
    }
    return result;
}

TEST(Processes, CreationAdmissionAndDuplicateNames) {
    ProcessManager os;
    EXPECT_THROW(os.create({"", 1}), std::invalid_argument);
    EXPECT_THROW(os.create({"p", 1}, -1), std::invalid_argument);
    EXPECT_EQ(os.table().size(), 0u);
    EXPECT_EQ(os.kernel().pending(), 0u);
    auto p = os.create({"same", 2}, 1);
    auto q = os.create({"same", 1}, 1);
    EXPECT_EQ(p, ProcessId{1});
    EXPECT_EQ(q, ProcessId{2});
    EXPECT_EQ(os.get(p).state, S::New);
    EXPECT_TRUE(os.ready().empty());
    os.run();
    EXPECT_EQ(os.get(p).first_dispatch, 1);
    EXPECT_EQ(os.get(q).first_dispatch, 3);
    EXPECT_EQ(os.get(q).waiting_time, 2);
    EXPECT_EQ(os.table().size(), 2u);
    EXPECT_THROW(os.create({"past", 2}, 1), std::invalid_argument);
    check_invariants(os);
}

TEST(Processes, UnknownPidOperationsAreExplicitErrors) {
    ProcessManager os;
    const ProcessId unknown{10};
    EXPECT_THROW((void)os.get(unknown), std::out_of_range);
    EXPECT_THROW(os.terminate(unknown), std::out_of_range);
    EXPECT_THROW(os.preempt(unknown), std::out_of_range);
    EXPECT_THROW(os.block(unknown, 1), std::out_of_range);
    EXPECT_THROW(os.table().validate_io_completion(unknown, 3), std::out_of_range);
    EXPECT_EQ(os.run(), 0u);
    EXPECT_FALSE(os.cpu().running());
    EXPECT_FALSE(os.cpu().target());
    EXPECT_TRUE(os.cpu().slices().empty());
}

TEST(Processes, RejectNewAndKillReadyWithoutAdvancingToCancelledArrival) {
    ProcessManager os;
    auto a = os.create({"a", 3});
    auto b = os.create({"b", 2});
    auto c = os.create({"c", 3}, 100);
    os.terminate(c);
    EXPECT_EQ(os.get(c).transitions.back().cause, Cause::Reject);
    EXPECT_FALSE(os.get(c).turnaround());
    os.pause_at(1);
    os.run();
    ASSERT_EQ(os.cpu().running(), a);
    os.terminate(b);
    EXPECT_TRUE(os.ready().empty());
    EXPECT_EQ(os.get(b).waiting_time, 1);
    EXPECT_THROW(os.terminate(b), std::logic_error);
    os.run();
    EXPECT_EQ(os.kernel().now(), 3);
    EXPECT_EQ(times(os, ProcessKind::ProcessTerminated), (std::vector<Tick>{0, 1, 3}));
    check_invariants(os);
}

TEST(Processes, KillRunningProcessReleasesCpuAndCancelsEndpoint) {
    ProcessManager os(1);
    auto a = os.create({"a", 100});
    auto b = os.create({"b", 2});
    os.pause_at(4);
    os.run();
    os.terminate(a);
    EXPECT_EQ(os.get(a).completion, 4);
    EXPECT_EQ(os.get(a).remaining, 96);
    ASSERT_TRUE(os.step());
    EXPECT_EQ(os.cpu().target(), b);
    os.run();
    EXPECT_EQ(os.get(b).first_dispatch, 5);
    EXPECT_EQ(os.kernel().now(), 7);
    EXPECT_THROW(os.preempt(a), std::logic_error);
    check_invariants(os);
}

TEST(Dispatch, SwitchNoticesPreserveOptionalSourcePid) {
    ProcessManager os(1);
    auto first = os.create({"a", 2});
    auto second = os.create({"b", 3});
    os.run();
    std::vector<ProcessEvent> switches;
    for (const auto& event : os.kernel().history()) {
        const auto* item = std::get_if<ProcessEvent>(&event.payload());
        if (item && item->kind == ProcessKind::ContextSwitchStarted) switches.push_back(*item);
    }
    ASSERT_EQ(switches.size(), 2u);
    EXPECT_EQ(switches[0].pid, first);
    EXPECT_FALSE(switches[0].related());
    EXPECT_EQ(switches[1].pid, second);
    EXPECT_EQ(switches[1].related(), first);
}

TEST(Dispatch, FreeFirstDispatchAndIdleGap) {
    EXPECT_THROW(ProcessManager(-1), std::invalid_argument);
    ProcessManager os(3);
    auto a = os.create({"first", 2}, 1);
    auto b = os.create({"after idle", 1}, 7);
    os.run();
    EXPECT_EQ(os.get(a).first_dispatch, 1);
    EXPECT_EQ(os.get(b).first_dispatch, 7);
    EXPECT_EQ(os.get(b).completion, 8);
    EXPECT_EQ(times(os, ProcessKind::ContextSwitchStarted), (std::vector<Tick>{1, 7}));
    EXPECT_TRUE(os.ready().empty());
    EXPECT_FALSE(os.cpu().running());
}

TEST(Dispatch, SelectedProcessRemainsReadyDuringOverhead) {
    ProcessManager os(3);
    auto a = os.create({"a", 1});
    auto b = os.create({"b", 2});
    auto c = os.create({"c", 1}, 2);
    os.pause_at(3);
    os.run();
    EXPECT_EQ(os.get(a).completion, 1);
    EXPECT_FALSE(os.cpu().running());
    EXPECT_EQ(os.cpu().target(), b);
    EXPECT_EQ(os.get(b).state, S::Ready);
    EXPECT_EQ(os.get(b).waiting_at(3), 3);
    EXPECT_EQ(os.get(b).cpu_time, 0);
    EXPECT_TRUE(os.ready().contains(c));
    check_invariants(os);
    os.resume();
    EXPECT_EQ(os.get(b).first_dispatch, 4);
    EXPECT_EQ(os.get(b).waiting_time, 4);
    EXPECT_EQ(os.get(c).first_dispatch, 9);
    EXPECT_EQ(os.kernel().now(), 10);
}

TEST(Dispatch, CancelInFlightSwitchAndReplaceTarget) {
    ProcessManager os(5);
    os.create({"a", 1});
    auto b = os.create({"b", 6});
    auto c = os.create({"c", 2});
    os.pause_at(2);
    os.run();
    ASSERT_EQ(os.cpu().target(), b);
    os.terminate(b);
    EXPECT_FALSE(os.get(b).first_dispatch);
    ASSERT_TRUE(os.step());
    EXPECT_EQ(os.cpu().target(), c);
    os.run();
    EXPECT_EQ(times(os, ProcessKind::ContextSwitchCancelled), (std::vector<Tick>{2}));
    EXPECT_EQ(os.get(c).first_dispatch, 2);
    EXPECT_EQ(os.kernel().now(), 4);
    check_invariants(os);
}

TEST(Dispatch, CancelAfterSwitchBeforeDispatch) {
    ProcessManager os;
    const auto id = os.create({"a", 5});
    while (auto event = os.step()) {
        if (std::holds_alternative<ContextSwitchCompleted>(event->payload())) break;
    }
    ASSERT_EQ(os.cpu().target(), id);
    os.terminate(id);
    os.run();
    EXPECT_FALSE(os.get(id).first_dispatch);
    EXPECT_EQ(os.kernel().now(), 0);
    EXPECT_TRUE(os.cpu().slices().empty());
    check_invariants(os);
}

TEST(Dispatch, PreemptionPreservesContextAcrossCompetingProcess) {
    ProcessManager os(1);
    auto a = os.create({"a", 6});
    auto b = os.create({"b", 2});
    os.pause_at(2);
    os.run();
    EXPECT_THROW(os.preempt(b), std::logic_error);
    os.preempt(a);
    EXPECT_EQ(os.get(a).state, S::Ready);
    EXPECT_EQ(os.get(a).pc, 2);
    EXPECT_EQ(os.get(a).remaining, 4);
    os.run();
    const std::vector<CpuSlice> expected{{a, 0, 2, 0, 2}, {b, 3, 5, 0, 2}, {a, 6, 10, 2, 6}};
    EXPECT_EQ(os.cpu().slices(), expected);
    EXPECT_EQ(os.get(a).waiting_time, 4);
    EXPECT_EQ(os.get(a).cpu_time, 6);
    EXPECT_EQ(times(os, ProcessKind::ProcessPreempted), (std::vector<Tick>{2}));
}

TEST(Dispatch, SameProcessResumesWithoutSwitchPenalty) {
    ProcessManager os(10);
    auto a = os.create({"a", 5});
    os.pause_at(1);
    os.run();
    os.preempt(a);
    os.resume();
    EXPECT_EQ(os.kernel().now(), 5);
    EXPECT_EQ(os.get(a).waiting_time, 0);
}

TEST(Dispatch, ReplacingLastDeadlineDoesNotLosePausedState) {
    for (int operation = 0; operation < 4; ++operation) {
        ProcessManager os;
        const auto a = os.create({"a", 5});
        os.pause_at(1);
        os.run();
        ASSERT_EQ(os.kernel().pending(), 1u);
        switch (operation) {
        case 0: os.exec(a, {"b", 2}); break;
        case 1: os.block(a, 2); break;
        case 2: os.terminate(a); break;
        case 3: os.exit(a); break;
        }
        ASSERT_EQ(os.kernel().status(), SimulationStatus::Paused);
        os.resume();
        EXPECT_EQ(os.kernel().status(), SimulationStatus::Completed);
        EXPECT_EQ(os.get(a).completion, operation == 0 ? 3 : operation == 1 ? 7 : 1);
        check_invariants(os);
    }
}

TEST(Dispatch, ReadOnlySelectorMustReturnAnEligiblePid) {
    ProcessManager os(0, [](const ReadyQueue&, const ProcessTable&, Tick) { return ProcessId{99}; });
    auto a = os.create({"a", 2});
    EXPECT_THROW(os.run(), std::logic_error);
    EXPECT_EQ(os.kernel().status(), SimulationStatus::Failed);
    EXPECT_EQ(os.get(a).state, S::Ready);
    EXPECT_FALSE(os.cpu().running());
    EXPECT_THROW(os.terminate(a), std::logic_error);
    os.reset();
    EXPECT_EQ(os.table().size(), 0u);
}

TEST(Dispatch, SelectorFailureAfterExternalPreemptionFailsClosed) {
    ProcessManager os(0, [](const ReadyQueue& ready, const ProcessTable&, Tick now) {
        if (now > 0) throw std::runtime_error("selection failed");
        return ready.entries().front();
    });
    auto a = os.create({"a", 4});
    os.pause_at(1);
    os.run();
    os.preempt(a);
    EXPECT_THROW(os.resume(), std::runtime_error);
    EXPECT_EQ(os.kernel().status(), SimulationStatus::Failed);
    EXPECT_TRUE(os.ready().contains(a));
    EXPECT_FALSE(os.cpu().running());
    EXPECT_THROW(os.create({"b", 2}), std::logic_error);
}

TEST(Dispatch, DeadlineOverflowStopsBeforeAssigningCpu) {
    ProcessManager os;
    const auto a = os.create({"large", 10}, std::numeric_limits<Tick>::max() - 1);
    EXPECT_THROW(os.run(), std::overflow_error);
    EXPECT_EQ(os.kernel().status(), SimulationStatus::Failed);
    EXPECT_FALSE(os.cpu().running());
    EXPECT_EQ(os.get(a).state, S::Ready);
    EXPECT_TRUE(os.ready().contains(a));
}

TEST(ProcessIo, BlockingRequiresPositiveDurationAndAnActiveCaller) {
    ProcessManager os;
    auto a = os.create({"a", 4});
    auto b = os.create({"b", 1});
    EXPECT_THROW(os.block(a, 1), std::logic_error);
    os.pause_at(1);
    os.run();
    EXPECT_THROW(os.block(b, 2), std::logic_error);
    EXPECT_THROW(os.block(a, -1), std::invalid_argument);
    EXPECT_THROW(os.block(a, 0), std::invalid_argument);
    EXPECT_THROW(os.block(a, std::numeric_limits<Tick>::max()), std::overflow_error);
    EXPECT_EQ(os.cpu().running(), a);
    os.block(a, 2);
    EXPECT_EQ(os.get(a).state, S::Blocked);
    EXPECT_EQ(os.get(a).io_due, 3);
    EXPECT_THROW(os.block(a, 2), std::logic_error);
    EXPECT_THROW(os.preempt(a), std::logic_error);
    EXPECT_THROW(os.table().validate_io_completion(a, 2), std::logic_error);
    os.run();
    EXPECT_EQ(os.get(a).completion, 6);
    EXPECT_EQ(os.get(a).cpu_time, 4);
    EXPECT_EQ(os.get(b).completion, 2);
    EXPECT_THROW(os.table().validate_io_completion(a, 3), std::logic_error);
    EXPECT_EQ(times(os, ProcessKind::ProcessUnblocked), (std::vector<Tick>{3}));
}

TEST(ProcessIo, TerminationCancelsIoWithoutAdvancingToStaleWakeup) {
    ProcessManager os;
    auto a = os.create({"a", 6, 0, 0, IoPlan{1, 100}});
    os.pause_at(2);
    os.run();
    ASSERT_EQ(os.get(a).state, S::Blocked);
    os.terminate(a);
    os.run();
    EXPECT_EQ(os.kernel().now(), 2);
    EXPECT_EQ(os.get(a).completion, 2);
    EXPECT_TRUE(times(os, ProcessKind::ProcessUnblocked).empty());
    EXPECT_FALSE(os.get(a).io_due);
    check_invariants(os);
}

TEST(ProcessIo, EndpointMustWinBeforeConflictingSameTickCommand) {
    ProcessManager os;
    auto a = os.create({"a", 5, 0, 0, IoPlan{2, 2}});
    os.pause_at(2);
    os.run();
    EXPECT_THROW(os.preempt(a), std::logic_error);
    EXPECT_THROW(os.exec(a, {"b", 2}), std::logic_error);
    os.resume();
    EXPECT_EQ(os.get(a).completion, 7);
    EXPECT_EQ(os.get(a).cpu_time, 5);
}

TEST(ProcessIo, PlannedIoTracksCpuProgressAcrossPreemption) {
    ProcessManager os;
    auto a = os.create({"a", 6, 0, 0, IoPlan{3, 2}});
    os.create({"b", 4});
    os.pause_at(1);
    os.run();
    os.preempt(a);
    os.run();
    EXPECT_EQ(times(os, ProcessKind::ProcessBlocked), (std::vector<Tick>{7}));
    EXPECT_EQ(times(os, ProcessKind::ProcessUnblocked), (std::vector<Tick>{9}));
    EXPECT_EQ(os.get(a).completion, 12);
}

void workload(ProcessManager& os) {
    EXPECT_EQ(os.create({"P1", 6, 0, 0, IoPlan{2, 3}}, 0), ProcessId{1});
    EXPECT_EQ(os.create({"P2", 4}, 1), ProcessId{2});
    EXPECT_EQ(os.create({"P3", 5}, 3), ProcessId{3});
}

TEST(ProcessIntegration, DemoMatchesIndependentTimelineAndEveryStepIsConsistent) {
    ProcessManager os(1);
    workload(os);
    check_invariants(os);
    while (os.step()) check_invariants(os);
    const ProcessId a{1}, b{2}, c{3};
    const std::vector<CpuSlice> expected{{a, 0, 2, 0, 2}, {b, 3, 7, 0, 4},
                                         {c, 8, 13, 0, 5}, {a, 14, 18, 2, 6}};
    EXPECT_EQ(os.cpu().slices(), expected);
    EXPECT_EQ(os.get(a).waiting_time, 9);
    EXPECT_EQ(os.get(b).waiting_time, 2);
    EXPECT_EQ(os.get(c).waiting_time, 5);
    EXPECT_EQ(os.get(a).turnaround(), 18);
    EXPECT_EQ(os.get(b).turnaround(), 6);
    EXPECT_EQ(os.get(c).turnaround(), 10);
    EXPECT_EQ(os.get(a).cpu_time + os.get(b).cpu_time + os.get(c).cpu_time, 15);
    EXPECT_EQ(times(os, ProcessKind::ProcessBlocked), (std::vector<Tick>{2}));
    EXPECT_EQ(times(os, ProcessKind::ProcessUnblocked), (std::vector<Tick>{5}));
    EXPECT_EQ(times(os, ProcessKind::ContextSwitchStarted), (std::vector<Tick>{0, 2, 7, 13}));
    EXPECT_EQ(times(os, ProcessKind::ProcessDispatched), (std::vector<Tick>{0, 3, 8, 14}));
    EXPECT_EQ(times(os, ProcessKind::ProcessTerminated), (std::vector<Tick>{7, 13, 18}));
    std::vector<Tick> switches, dispatches, requests, completions;
    for (const auto& event : os.kernel().history()) {
        const auto& data = event.payload();
        if (std::holds_alternative<ContextSwitchCompleted>(data)) switches.push_back(event.timestamp());
        if (std::holds_alternative<CpuDispatch>(data)) {
            ASSERT_GT(switches.size(), dispatches.size());
            dispatches.push_back(event.timestamp());
        }
        if (std::holds_alternative<IoRequest>(data)) requests.push_back(event.timestamp());
        if (std::holds_alternative<IoCompleted>(data)) completions.push_back(event.timestamp());
    }
    EXPECT_EQ(switches, (std::vector<Tick>{0, 3, 8, 14}));
    EXPECT_EQ(dispatches, switches);
    EXPECT_EQ(requests, (std::vector<Tick>{2}));
    EXPECT_EQ(completions, (std::vector<Tick>{5}));
    EXPECT_EQ(os.kernel().state(), (SimulationState{SimulationStatus::Completed, 18, 0, 36}));
}

TEST(ProcessIntegration, ResetAndExecutionModesReproduceAllRecordsAndPcbs) {
    ProcessManager reference(1), os(1);
    workload(reference);
    reference.run();
    for (int trial = 0; trial < 12; ++trial) {
        os.reset();
        EXPECT_EQ(os.table().size(), 0u);
        EXPECT_TRUE(os.cpu().slices().empty());
        EXPECT_TRUE(os.kernel().history().empty());
        workload(os);
        if (trial % 3 == 0) os.run();
        else if (trial % 3 == 1) { while (os.step()) {} }
        else { while (os.run_for(5)) {} }
        check_invariants(os);
        ASSERT_EQ(os.kernel().state(), reference.kernel().state());
        EXPECT_EQ(os.kernel().history(), reference.kernel().history());
        EXPECT_EQ(os.cpu().slices(), reference.cpu().slices());
        EXPECT_EQ(os.table().entries(), reference.table().entries());
        for (std::size_t i = 0; i < os.kernel().log().size(); ++i) {
            EXPECT_EQ(os.kernel().log().at(i), reference.kernel().log().at(i));
        }
    }
}
} // namespace
} // namespace kernelx
