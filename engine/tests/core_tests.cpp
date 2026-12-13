#include "core/SimulationEngine.hpp"
#include <gtest/gtest.h>
#include <algorithm>
#include <limits>
#include <stdexcept>

namespace kernelx {
TEST(Clock, StartsAtZero) {
    EXPECT_EQ(SimulationClock{}.now(), 0);
}

TEST(Clock, AbsoluteAndRelativeAdvance) {
    SimulationClock clock;
    clock.advance_to(8);
    clock.advance_to(8);
    clock.advance_by(3);
    EXPECT_EQ(clock.now(), 11);
}

TEST(Clock, Reset) {
    SimulationClock clock;
    clock.advance_by(10);
    clock.reset();
    EXPECT_EQ(clock.now(), 0);
}

TEST(Clock, InvalidMovementIsAtomic) {
    SimulationClock clock;
    clock.advance_to(5);
    EXPECT_THROW(clock.advance_to(4), std::invalid_argument);
    EXPECT_THROW(clock.advance_by(-1), std::invalid_argument);
    EXPECT_EQ(clock.now(), 5);
}

TEST(Clock, ProtectsSignedBoundary) {
    SimulationClock clock;
    constexpr auto max = std::numeric_limits<Tick>::max();
    clock.advance_by(max);
    EXPECT_THROW(clock.advance_by(1), std::overflow_error);
    EXPECT_EQ(clock.now(), max);
}

TEST(Event, CarriesTypedMetadata) {
    SimulationEvent event(9, 2, ProcessArrival{42});
    EXPECT_EQ(event.timestamp(), 9);
    EXPECT_EQ(event.sequence(), 2u);
    EXPECT_EQ(std::get<ProcessArrival>(event.payload()).pid, 42);
    EXPECT_TRUE(std::holds_alternative<TimerInterrupt>(SimulationEvent(0, 1, TimerInterrupt{}).payload()));
}

TEST(Event, RejectsInvalidFields) {
    EXPECT_THROW(SimulationEvent(-1, 1, TimerInterrupt{}), std::invalid_argument);
    EXPECT_THROW(SimulationEvent(0, 0, TimerInterrupt{}), std::invalid_argument);
    EXPECT_THROW(SimulationEvent(0, 1, ProcessArrival{0}), std::invalid_argument);
    EXPECT_THROW(SimulationEvent(0, 1, ProcessArrival{-2}), std::invalid_argument);
}

TEST(Queue, EmptyRetrieval) {
    EventQueue queue;
    EXPECT_TRUE(queue.empty());
    EXPECT_EQ(queue.peek(), nullptr);
    EXPECT_FALSE(queue.pop());
    EXPECT_EQ(queue.size(), 0u);
}

TEST(Queue, EarliestFirst) {
    EventQueue queue;
    for (Tick t : {7, 1, 4}) queue.schedule(t, TimerInterrupt{});
    ASSERT_NE(queue.peek(), nullptr);
    EXPECT_EQ(queue.peek()->timestamp(), 1);
    EXPECT_EQ(queue.size(), 3u);
    for (Tick t : {1, 4, 7}) EXPECT_EQ(queue.pop().value().timestamp(), t);
    EXPECT_TRUE(queue.empty());
}

TEST(Queue, TiesUseInsertionOrderAcrossTypes) {
    EventQueue queue;
    queue.schedule(3, TimerInterrupt{});
    queue.schedule(3, ProcessArrival{9});
    queue.schedule(3, ProcessArrival{1});
    for (Sequence i = 1; i <= 3; ++i) EXPECT_EQ(queue.pop().value().sequence(), i);
}

TEST(Queue, FailedInsertionsDoNotConsumeIds) {
    EventQueue queue;
    EXPECT_EQ(queue.schedule(0, TimerInterrupt{}), 1u);
    EXPECT_THROW(queue.schedule(-1, TimerInterrupt{}), std::invalid_argument);
    EXPECT_THROW(queue.schedule(0, ProcessArrival{0}), std::invalid_argument);
    EXPECT_EQ(queue.size(), 1u);
    EXPECT_EQ(queue.schedule(0, TimerInterrupt{}), 2u);
}

TEST(Queue, ResetRestartsSequence) {
    EventQueue queue;
    queue.schedule(4, TimerInterrupt{});
    queue.reset();
    EXPECT_TRUE(queue.empty());
    EXPECT_EQ(queue.schedule(0, TimerInterrupt{}), 1u);
}

TEST(Engine, InitialAndIdleState) {
    SimulationEngine engine;
    EXPECT_FALSE(engine.step());
    EXPECT_EQ(engine.run(), 0u);
    EXPECT_EQ(engine.now(), 0);
    EXPECT_EQ(engine.pending(), 0u);
    EXPECT_TRUE(engine.history().empty());
}

TEST(Engine, SchedulingDoesNotAdvanceTime) {
    SimulationEngine engine;
    EXPECT_EQ(engine.schedule(42, ProcessArrival{1}), 1u);
    EXPECT_EQ(engine.pending(), 1u);
    EXPECT_EQ(engine.now(), 0);
    EXPECT_TRUE(engine.history().empty());
}

TEST(Engine, StepConsumesExactlyOne) {
    SimulationEngine engine;
    engine.schedule(5, TimerInterrupt{});
    engine.schedule(2, ProcessArrival{2});
    auto event = engine.step();
    ASSERT_TRUE(event);
    EXPECT_EQ(engine.now(), 2);
    EXPECT_EQ(engine.pending(), 1u);
    ASSERT_EQ(engine.history().size(), 1u);
    EXPECT_EQ(engine.history().front(), event.value());
    EXPECT_EQ(event->sequence(), 2u);
}

TEST(Engine, RunDrainsRemainingEventsAndPreservesHistory) {
    SimulationEngine engine;
    engine.schedule(0, ProcessArrival{1});
    engine.schedule(5, TimerInterrupt{});
    engine.schedule(2, ProcessArrival{2});
    ASSERT_TRUE(engine.step());
    EXPECT_EQ(engine.run(), 2u);
    EXPECT_FALSE(engine.step());
    EXPECT_EQ(engine.now(), 5);
    EXPECT_EQ(engine.pending(), 0u);
    const std::vector<SimulationEvent> expected{
        {0, 1, ProcessArrival{1}}, {2, 3, ProcessArrival{2}}, {5, 2, TimerInterrupt{}}
    };
    EXPECT_EQ(engine.history(), expected);
}

TEST(Engine, RejectsPastAndAcceptsPresent) {
    SimulationEngine engine;
    EXPECT_THROW(engine.schedule(-1, TimerInterrupt{}), std::invalid_argument);
    engine.schedule(5, TimerInterrupt{});
    engine.run();
    EXPECT_THROW(engine.schedule(4, TimerInterrupt{}), std::invalid_argument);
    EXPECT_EQ(engine.pending(), 0u);
    EXPECT_EQ(engine.schedule(5, TimerInterrupt{}), 2u);
    EXPECT_EQ(engine.run(), 1u);
    EXPECT_EQ(engine.now(), 5);
}

TEST(Engine, ResetClearsHistoryAndPendingWork) {
    SimulationEngine engine;
    engine.schedule(5, TimerInterrupt{});
    engine.schedule(6, TimerInterrupt{});
    ASSERT_TRUE(engine.step());
    engine.reset();
    EXPECT_EQ(engine.now(), 0);
    EXPECT_EQ(engine.pending(), 0u);
    EXPECT_TRUE(engine.history().empty());
    EXPECT_EQ(engine.schedule(0, TimerInterrupt{}), 1u);
}

TEST(Engine, RepeatedWorkloadMatchesStableSort) {
    SimulationEngine engine;
    std::vector<SimulationEvent> expected;
    for (int i = 1; i <= 500; ++i) {
        expected.emplace_back((i * 37) % 17, static_cast<Sequence>(i), ProcessArrival{i});
    }
    auto ordered = expected;
    std::stable_sort(ordered.begin(), ordered.end(), [](const auto& a, const auto& b) {
        return a.timestamp() < b.timestamp();
    });
    for (int run = 0; run < 3; ++run) {
        engine.reset();
        for (const auto& e : expected) engine.schedule(e.timestamp(), e.payload());
        EXPECT_EQ(engine.run(), expected.size());
        EXPECT_EQ(engine.history(), ordered);
    }
}
} // namespace kernelx
