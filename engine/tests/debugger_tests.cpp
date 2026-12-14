#include "debugger/DebuggerController.hpp"
#include "scheduler/SchedulingMetrics.hpp"
#include <gtest/gtest.h>

namespace kernelx {
namespace {
using enum ReplacementAlgorithm;
constexpr ProcessId p{1}, q{2};
constexpr VirtualAddress address{42};
constexpr VirtualPage page{0};

DebuggerController fixture(ReplacementAlgorithm policy = Fifo, std::size_t interval = 10,
                           SchedulingAlgorithm scheduler = SchedulingAlgorithm::RoundRobin) {
    MemoryConfig cfg;
    cfg.tlb_capacity = 2;
    cfg.physical_bytes = 512;
    cfg.replacement = policy;
    ProcessManager source{Scheduler{scheduler, 2}, 1, cfg};
    source.create({"reader", 7, 1, 0, IoPlan{2, 4}});
    source.create({"worker", 6, 2});
    auto& vm = source.memory();
    vm.reserve_page(p, page);
    vm.reserve_page(q, page);
    vm.reserve_page(q, VirtualPage{1});
    const ReferenceTrace trace{{1, p, address, AccessType::Write}, {2, q, address},
        {3, p, VirtualAddress{43}}, {4, q, VirtualAddress{298}, AccessType::Write},
        {5, p, address}, {6, q, VirtualAddress{298}}};
    vm.prepare_trace(trace);
    for (const auto& r : trace) vm.schedule_access(static_cast<Tick>(r.sequence), r.pid, r.address, r.access);
    return DebuggerController{source, "io", interval};
}

SimulationSnapshot image(const DebuggerController& d) { return StateCodec::capture(d.simulation()); }

TEST(Debugger, EmptyEndpointsAndInvalidSetup) {
    ProcessManager os;
    DebuggerController d{os};
    EXPECT_FALSE(d.step_backward());
    EXPECT_FALSE(d.step_forward());
    EXPECT_EQ(d.position(), EventPosition{});
    EXPECT_EQ(d.timeline().points.size(), 1u);
    EXPECT_EQ(d.snapshots().list().size(), 1u);
    EXPECT_TRUE(d.compare(SnapshotId{1}, d.checkpoint()).identical);
    EXPECT_THROW((DebuggerController{os, "", 10}), std::invalid_argument);
    EXPECT_THROW((DebuggerController{os, "bad", 0}), std::invalid_argument);
    os.create({"job", 1});
    os.step();
    EXPECT_THROW((DebuggerController{os}), std::invalid_argument);
}

TEST(Debugger, ManualCheckpointsAreImmutableAndDescribeTheBoundary) {
    auto d = fixture();
    d.run_until_time(3);
    const auto before = image(d);
    const auto a = d.checkpoint();
    const auto b = d.checkpoint();
    EXPECT_NE(a, b);
    const auto& snapshot = d.snapshots().get(a);
    EXPECT_EQ(image(d), before);
    EXPECT_EQ(snapshot.metadata.position, EventPosition{42});
    EXPECT_EQ(snapshot.metadata.time, 3);
    EXPECT_EQ(snapshot.metadata.last_executed, d.simulation().kernel().history().back().sequence());
    EXPECT_EQ(snapshot.metadata.branch, d.active_branch());
    EXPECT_EQ(snapshot.metadata.kind, CheckpointKind::Manual);
    EXPECT_EQ(snapshot.metadata.scenario, "io");
    EXPECT_EQ(snapshot.metadata.schema, snapshot_schema);
    EXPECT_EQ(snapshot.metadata.status, SimulationStatus::Paused);
    EXPECT_GT(snapshot.metadata.bytes, 0u);
    d.run();
    const auto last = d.checkpoint();
    const auto final = image(d);
    EXPECT_EQ(snapshot.state, before);
    EXPECT_EQ(d.snapshots().get(b).state, before);
    d.restore(a);
    EXPECT_EQ(image(d), before);
    d.restore(last);
    EXPECT_EQ(image(d), final);
    EXPECT_EQ(d.simulation().kernel().status(), SimulationStatus::Completed);
    EXPECT_FALSE(d.step_forward());
    d.restore(SnapshotId{1});
    EXPECT_EQ(d.position(), EventPosition{});
    EXPECT_EQ(d.simulation().kernel().status(), SimulationStatus::Ready);
}

TEST(Debugger, ExactCheckpointIntervalsAndTimelineMetadata) {
    for (std::size_t interval : {10u, 50u, 100u}) {
        auto d = fixture(Fifo, interval);
        d.run();
        auto timeline = d.timeline();
        EXPECT_EQ(timeline.completion, EventPosition{117});
        EXPECT_EQ(timeline.cursor, EventPosition{117});
        ASSERT_EQ(timeline.points.size(), 118u);
        ASSERT_EQ(timeline.checkpoints.size(), 1 + 117 / interval);
        for (std::size_t i = 0; i < timeline.checkpoints.size(); ++i) {
            EXPECT_EQ(timeline.checkpoints[i].position, EventPosition{i * interval});
            EXPECT_EQ(timeline.checkpoints[i].id, SnapshotId{i + 1});
            EXPECT_EQ(timeline.checkpoints[i].kind, i ? CheckpointKind::Automatic : CheckpointKind::Initial);
        }
        const auto final = image(d);
        d.seek(EventPosition{47});
        EXPECT_EQ(d.timeline().cursor, EventPosition{47});
        EXPECT_EQ(d.timeline().completion, timeline.completion);
        d.latest();
        EXPECT_EQ(image(d), final);
        EXPECT_EQ(d.snapshots().list().size(), timeline.checkpoints.size());
    }
}

TEST(Debugger, OneStepDoesNotDrainSameTimestampAndSequenceIsNotExecutionPosition) {
    ProcessManager os;
    os.create({"first inserted", 1}, 8);
    os.create({"first admitted", 1}, 1);
    DebuggerController d{os};
    ASSERT_TRUE(d.step_forward());
    EXPECT_EQ(d.position(), EventPosition{1});
    EXPECT_EQ(d.simulation().kernel().now(), 0);
    ASSERT_TRUE(d.step_forward());
    EXPECT_EQ(d.simulation().kernel().now(), 0);
    EXPECT_EQ(d.history().at(d.position()).event.sequence(), 3u);
    const auto second = image(d);
    d.run();
    d.seek_sequence(3);
    EXPECT_EQ(image(d), second);
    d.seek_sequence(2);
    EXPECT_EQ(d.simulation().kernel().now(), 8);
    d.seek_time(0);
    EXPECT_EQ(image(d), second);
    d.seek_time(7);
    EXPECT_EQ(d.simulation().kernel().now(), 2);
    d.seek_time(99);
    EXPECT_EQ(d.simulation().kernel().now(), 9);
    d.beginning();
    EXPECT_EQ(d.position(), EventPosition{0});
    EXPECT_FALSE(d.step_backward());
}

TEST(Debugger, InvalidNavigationAndBudgetDoNotCorruptHistory) {
    auto d = fixture();
    EXPECT_THROW(d.run(3), std::length_error);
    EXPECT_EQ(d.position(), EventPosition{3});
    const auto saved = image(d);
    EXPECT_THROW(d.seek(EventPosition{4}), std::out_of_range);
    EXPECT_THROW(d.seek_sequence(0), std::out_of_range);
    EXPECT_THROW(d.seek_time(-1), std::out_of_range);
    EXPECT_THROW(d.restore(SnapshotId{50}), std::out_of_range);
    EXPECT_THROW((void)d.compare(SnapshotId{1}, SnapshotId{99}), std::out_of_range);
    EXPECT_THROW((void)d.history().at(EventPosition{}), std::out_of_range);
    EXPECT_THROW(d.run_until(EventPosition{1}), std::invalid_argument);
    EXPECT_EQ(image(d), saved);
    d.run_until_time(2);
    EXPECT_THROW(d.run_until_time(1), std::invalid_argument);
    EXPECT_THROW(d.run_until(EventPosition{1000}), std::out_of_range);
    EXPECT_EQ(d.position(), d.history().end());
    EXPECT_EQ(d.simulation().kernel().status(), SimulationStatus::Completed);
}

TEST(Debugger, UndoReversesAnActualDirtyEvictionAndPendingNotices) {
    auto d = fixture(Fifo, 50);
    d.run_until_time(3);
    const auto saved = image(d);
    EXPECT_EQ(saved.kernel.heap.size(), 5u);
    EXPECT_TRUE(saved.memory.view.spaces[0].entries.at(page).dirty);
    ASSERT_TRUE(d.step_forward());
    EXPECT_EQ(d.position(), EventPosition{43});
    EXPECT_EQ(d.simulation().kernel().pending(), 16u);
    EXPECT_EQ(d.simulation().memory().performance().write_backs, 1u);
    EXPECT_FALSE(d.simulation().memory().space(p).table().at(page).present());
    const auto after = image(d);
    ASSERT_TRUE(d.step_backward());
    EXPECT_EQ(image(d), saved);
    EXPECT_EQ(d.simulation().memory().tlb().size(), 2u);
    EXPECT_EQ(d.history().end(), EventPosition{43});
    ASSERT_TRUE(d.step_forward());
    EXPECT_EQ(image(d), after);
    EXPECT_EQ(d.history().entries().size(), 43u);
}

TEST(Debugger, EveryPositionMatchesWhileWalkingBackToTheStart) {
    auto d = fixture(Lru, 7);
    std::vector<SimulationSnapshot> states{image(d)};
    while (d.step_forward()) states.push_back(image(d));
    while (d.step_backward()) {
        SCOPED_TRACE(count(d.position()));
        ASSERT_EQ(image(d), states.at(count(d.position())));
        EXPECT_NO_THROW(StateCodec::validate(image(d)));
    }
    EXPECT_EQ(image(d), states.front());
    d.latest();
    EXPECT_EQ(image(d), states.back());
}

TEST(Debugger, HistoryFiltersIncludeDecisionsTransitionsAndVictimIdentity) {
    auto d = fixture();
    d.run();
    const auto& h = d.history();
    const auto& log = d.simulation().kernel().log();
    EXPECT_EQ(h.filter(EventFilter::All).size(), log.size());
    EXPECT_FALSE(h.filter(EventFilter::Scheduling, q).empty());
    EXPECT_FALSE(h.filter(EventFilter::Transitions, p).empty());
    EXPECT_TRUE(h.filter(EventFilter::All, ProcessId{99}).empty());
    std::vector<Decision> decisions;
    std::vector<Transition> changes;
    std::vector<CpuSlice> slices;
    std::size_t writes = 0, requests = 0;
    for (const auto& row : h.entries()) {
        const auto record = log.at(count(row.position) - 1);
        EXPECT_EQ(row.event, record.event);
        EXPECT_EQ(row.outcome, record.outcome);
        EXPECT_EQ(row.origin, BranchId{1});
        for (const auto& item : row.transitions) if (item.pid == p) changes.push_back(item.change);
        decisions.insert(decisions.end(), row.decisions.begin(), row.decisions.end());
        slices.insert(slices.end(), row.closed_slices.begin(), row.closed_slices.end());
    }
    for (auto position : h.filter(EventFilter::Memory)) {
        const auto& row = h.at(position);
        const auto kind = memory_kind(row.event.payload());
        if (kind == MemoryKind::DirtyPageWriteBack) {
            ++writes;
            EXPECT_TRUE(row.involves(p));
            EXPECT_TRUE(row.involves(q));
            EXPECT_EQ(std::get<ReplacementInfo>(row.memory.value()).victim.page, (FrameOwner{p, page}));
        }
        if (kind == MemoryKind::AccessRequested) ++requests;
    }
    EXPECT_EQ(requests, 6u);
    EXPECT_EQ(writes, 1u);
    EXPECT_EQ(changes, d.simulation().get(p).transitions);
    EXPECT_EQ(decisions, d.simulation().scheduler()->decisions());
    EXPECT_EQ(slices, d.simulation().cpu().slices());
}

TEST(Debugger, ReplayerRejectsDifferentExecutionWithSameClock) {
    auto d = fixture();
    ASSERT_TRUE(d.step_forward());
    ProcessManager other;
    other.pause_at(0);
    EXPECT_THROW(EventReplayer::replay(other, d.history().at(EventPosition{1})), std::logic_error);
}

TEST(Debugger, RepeatedReplayCoversSixSchedulersAndThreeReplacementPolicies) {
    for (auto policy : {Fifo, Lru, Optimal}) {
        for (auto scheduler : algorithms) {
            SCOPED_TRACE(to_string(scheduler));
            SCOPED_TRACE(to_string(policy));
            auto d = fixture(policy, 12, scheduler);
            d.run_until_time(3);
            const auto middle = d.checkpoint();
            d.run();
            const auto final = image(d);
            const auto chart = gantt_chart(d.simulation());
            const auto metrics = measure(d.simulation(), chart);
            const auto history = d.history().entries();
            for (auto checkpoint : {SnapshotId{1}, middle, SnapshotId{1}, middle}) {
                d.restore(checkpoint);
                d.run();
                d.simulation().memory().finish_trace();
                EXPECT_EQ(image(d), final);
                EXPECT_EQ(gantt_chart(d.simulation()), chart);
                EXPECT_EQ(measure(d.simulation(), chart), metrics);
                EXPECT_EQ(d.history().entries(), history);
                EXPECT_EQ(d.simulation().kernel().pending(), 0u);
            }
        }
    }
}

TEST(Debugger, SharedLogBlocksPreserveOldPrefixesAcrossManualCheckpointsAndBranches) {
    ProcessManager os{Scheduler{SchedulingAlgorithm::RoundRobin, 1}};
    os.create({"long", 2000});
    DebuggerController d{os, "long", 50};
    d.run_until(EventPosition{2048});
    const auto old = d.checkpoint();
    const auto saved = image(d);
    d.run_until(EventPosition{4096});
    const auto complete = image(d);
    d.seek(EventPosition{2048});
    EXPECT_EQ(image(d), saved);
    d.branch("new", AddJob{{"small", 4}});
    d.run_until(EventPosition{3000});
    d.beginning();
    d.run_until(EventPosition{2048});
    EXPECT_TRUE(d.simulation().table().entries().contains(q));
    d.restore(old);
    EXPECT_EQ(image(d), saved);
    d.latest();
    EXPECT_EQ(image(d), complete);
    EXPECT_LT(d.snapshots().get(old).metadata.bytes, saved.new_bytes());
}

TEST(DebuggerBranch, NewWorkloadPreservesParentAndReplaysCrossingFork) {
    auto d = fixture();
    d.run();
    const auto final = image(d);
    const auto rows = d.history().entries();
    const auto root = d.active_branch();
    d.seek_time(3);
    const auto child = d.branch("extra", AddJob{{"extra", 3}});
    EXPECT_NE(child, root);
    EXPECT_EQ(d.timeline().branch.fork, EventPosition{42});
    EXPECT_EQ(d.timeline().branch.parent, root);
    EXPECT_EQ(d.timeline().edits, (std::vector<EventPosition>{EventPosition{42}}));
    EXPECT_EQ(d.history().end(), EventPosition{42});
    EXPECT_EQ(d.history().entries().back().origin, root);
    const auto edited = image(d);
    d.run();
    EXPECT_EQ(d.position(), EventPosition{134});
    EXPECT_EQ(d.simulation().kernel().now(), 23);
    EXPECT_EQ(d.history().entries().back().origin, child);
    const auto new_final = image(d);
    EXPECT_EQ(d.history(root).entries(), rows);
    d.beginning();
    d.run_until(EventPosition{42});
    EXPECT_EQ(image(d), edited);
    d.run();
    EXPECT_EQ(image(d), new_final);
    d.select_branch(root);
    EXPECT_EQ(image(d), final);
    EXPECT_EQ(d.simulation().kernel().now(), 17);
    d.select_branch(child);
    EXPECT_EQ(image(d), new_final);
}

TEST(DebuggerBranch, NestedAtSameBoundaryAndRootEditsRemainRepeatable) {
    auto d = fixture();
    const auto first = d.branch("protected", ProtectPage{p, page, {true, false, false}});
    const auto second = d.branch("another read", ScheduleAccess{2, q, address, AccessType::Read});
    d.run_until_time(4);
    const auto third = d.branch("terminate", TerminateJob{q});
    const auto fourth = d.branch("replacement job", AddJob{{"another", 3}});
    d.run();
    const auto final = image(d);
    EXPECT_EQ(final.memory.view.statistics.permission_violations, 1u);
    EXPECT_EQ(final.memory.references.size(), 7u);
    EXPECT_EQ(d.branches().size(), 5u);
    EXPECT_EQ(d.timeline().branch.parent, third);
    d.beginning();
    d.run();
    EXPECT_EQ(image(d), final);
    d.select_branch(first);
    EXPECT_EQ(d.position(), EventPosition{});
    d.select_branch(second);
    EXPECT_EQ(d.simulation().get(q).state, ProcessState::Running);
    d.select_branch(fourth);
    EXPECT_EQ(image(d), final);
}

TEST(DebuggerBranch, FailedEditsDoNotReplaceTheLiveStateOrCreateCheckpoints) {
    auto d = fixture(Optimal);
    d.run_until_time(3);
    const auto before = image(d);
    const auto count_before = d.snapshots().list().size();
    EXPECT_THROW(d.branch("", TerminateJob{q}), std::invalid_argument);
    EXPECT_THROW(d.branch("main", TerminateJob{q}), std::invalid_argument);
    EXPECT_THROW(d.branch("unknown", TerminateJob{ProcessId{14}}), std::out_of_range);
    EXPECT_THROW(d.branch("past", AddJob{{"invalid", 1}, 2}), std::invalid_argument);
    EXPECT_THROW(d.branch("access", (ScheduleAccess{4, p, address, AccessType::Read})), std::invalid_argument);
    EXPECT_THROW(d.select_branch(BranchId{42}), std::out_of_range);
    EXPECT_EQ(d.branches().size(), 1u);
    EXPECT_EQ(d.snapshots().list().size(), count_before);
    EXPECT_EQ(image(d), before);
}

TEST(DebuggerDiff, ProcessCpuMemoryAndTranslationChangesAreStructuredAndReversible) {
    auto d = fixture();
    d.run_until_time(1);
    const auto a = d.checkpoint();
    d.run_until_time(4);
    const auto b = d.checkpoint();
    const auto before_compare = image(d);
    const auto delta = d.compare(a, b);
    EXPECT_FALSE(delta.identical);
    EXPECT_EQ(delta.kernel.before.now, 1);
    EXPECT_EQ(delta.kernel.after.now, 4);
    EXPECT_TRUE(delta.ready.changed());
    EXPECT_EQ(delta.running.before, p);
    EXPECT_EQ(delta.running.after, q);
    EXPECT_EQ(delta.processes.at(p).before->state, ProcessState::Running);
    EXPECT_EQ(delta.processes.at(p).after->state, ProcessState::Blocked);
    EXPECT_EQ(delta.processes.at(q).after->remaining, 5);
    EXPECT_EQ(delta.switches.before, 0u);
    EXPECT_EQ(delta.switches.after, 1u);
    EXPECT_FALSE(delta.segments.added.empty());
    EXPECT_FALSE(delta.decisions.added.empty());
    EXPECT_EQ(delta.frames.size(), 2u);
    EXPECT_EQ(delta.pages.size(), 3u);
    EXPECT_TRUE(delta.pages.at({p, page}).before->dirty);
    EXPECT_FALSE(delta.pages.at({p, page}).after->present());
    EXPECT_EQ(delta.translations.size(), 3u);
    EXPECT_FALSE(delta.translations.at({p, page}).after);
    EXPECT_EQ(delta.performance.before.free_frames, 1u);
    EXPECT_EQ(delta.performance.after.free_frames, 0u);
    EXPECT_EQ(delta.performance.after.tlb.hits, 1u);
    EXPECT_EQ(delta.performance.after.tlb.misses, 3u);
    EXPECT_EQ(delta.faults.added.size(), 2u);
    EXPECT_EQ(d.compare(b, a).faults.removed, delta.faults.added);
    const auto same = d.compare(b, d.checkpoint());
    EXPECT_TRUE(same.identical);
    EXPECT_TRUE(same.pages.empty());
    EXPECT_TRUE(same.processes.empty());
    EXPECT_EQ(image(d), before_compare);
}

TEST(DebuggerDiff, CreationTerminationAndChangedCacheMapping) {
    auto d = fixture();
    d.run_until_time(1);
    const auto first = d.checkpoint();
    d.run_until_time(5);
    const auto second = d.checkpoint();
    const auto delta = d.compare(first, second);
    EXPECT_EQ(delta.translations.at({p, page}).before->frame, FrameId{0});
    EXPECT_EQ(delta.translations.at({p, page}).after->frame, FrameId{1});
    d.branch("added", AddJob{{"third", 1}});
    const auto third = d.checkpoint();
    EXPECT_EQ(d.compare(second, third).created, (std::vector<ProcessId>{ProcessId{3}}));
    EXPECT_EQ(d.compare(third, second).removed, (std::vector<ProcessId>{ProcessId{3}}));
    d.run();
    EXPECT_EQ(d.compare(third, d.checkpoint()).terminated, (std::vector<ProcessId>{p, q, ProcessId{3}}));
}
} // namespace
} // namespace kernelx
