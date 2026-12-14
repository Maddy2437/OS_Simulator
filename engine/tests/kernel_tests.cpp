#include "core/SimulationEngine.hpp"
#include <gtest/gtest.h>
#include <limits>
#include <stdexcept>
#include <vector>

namespace kernelx {
namespace {
using Status = SimulationStatus;
using Outcome = EventOutcome;

TEST(Queue, ReverseTimestampsAndEqualTimeGroupsAtVolume) {
    EventQueue queue;
    constexpr Sequence count = 100'000;
    constexpr Sequence group = 10;
    for (Sequence i = 0; i < count; ++i) {
        auto tick = static_cast<Tick>((count - 1 - i) / group);
        ASSERT_EQ(queue.schedule(tick, TimerInterrupt{}), i + 1);
    }
    EXPECT_EQ(queue.size(), count);
    for (Sequence i = 0; i < count; ++i) {
        const auto event = queue.pop().value();
        ASSERT_EQ(event.timestamp(), static_cast<Tick>(i / group));
        ASSERT_EQ(event.sequence(), count - (i / group + 1) * group + i % group + 1);
    }
    EXPECT_FALSE(queue.pop());
}

TEST(Queue, DuplicateInputsReceiveDistinctIdsEvenAcrossDrains) {
    EventQueue queue;
    for (Sequence id = 1; id <= 3; ++id) {
        EXPECT_EQ(queue.schedule(1, IoRequest{1}), id);
        EXPECT_EQ(queue.pop().value().sequence(), id);
    }
}

TEST(Lifecycle, InitializationAndEmptyExecution) {
    SimulationEngine engine;
    EXPECT_EQ(engine.state(), (SimulationState{Status::Created, 0, 0, 0}));
    engine.initialize();
    EXPECT_EQ(engine.status(), Status::Ready);
    EXPECT_THROW(engine.initialize(), std::logic_error);
    EXPECT_EQ(engine.run(), 0u);
    EXPECT_EQ(engine.status(), Status::Completed);
    EXPECT_FALSE(engine.step());
    EXPECT_EQ(engine.status(), Status::Completed);
    EXPECT_THROW(engine.resume(), std::logic_error);
    EXPECT_THROW(engine.initialize(), std::logic_error);
    engine.reset();
    EXPECT_EQ(engine.status(), Status::Created);
    EXPECT_FALSE(engine.step());
    EXPECT_EQ(engine.status(), Status::Completed);
}

TEST(Lifecycle, InvalidControlsAndSchedulingKeepState) {
    SimulationEngine engine;
    const auto initial = engine.state();
    EXPECT_THROW(engine.run_for(0), std::invalid_argument);
    EXPECT_THROW(engine.schedule(0, IoRequest{-1}), std::invalid_argument);
    EXPECT_THROW(engine.pause(), std::logic_error);
    EXPECT_THROW(engine.resume(), std::logic_error);
    EXPECT_EQ(engine.state(), initial);
    EXPECT_EQ(engine.schedule(5, TimerInterrupt{}), 1u);
    EXPECT_EQ(engine.status(), Status::Ready);
    EXPECT_THROW(engine.pause(), std::logic_error);
    EXPECT_THROW(engine.resume(), std::logic_error);
    EXPECT_EQ(engine.run(), 1u);
    EXPECT_THROW(engine.schedule(4, TimerInterrupt{}), std::invalid_argument);
    EXPECT_EQ(engine.status(), Status::Completed);
    EXPECT_EQ(engine.schedule(5, TimerInterrupt{}), 2u);
    EXPECT_EQ(engine.status(), Status::Ready);
    EXPECT_EQ(engine.run(), 1u);
    EXPECT_EQ(engine.state(), (SimulationState{Status::Completed, 5, 0, 2}));
}

TEST(Lifecycle, SingleStepAndBoundedExecutionYieldBetweenEvents) {
    SimulationEngine engine;
    for (Tick t = 1; t <= 4; ++t) engine.schedule(t, TimerInterrupt{});
    ASSERT_TRUE(engine.step());
    EXPECT_EQ(engine.state(), (SimulationState{Status::Paused, 1, 3, 1}));
    EXPECT_THROW(engine.pause(), std::logic_error);
    EXPECT_THROW(engine.initialize(), std::logic_error);
    engine.schedule(1, IoRequest{1});
    EXPECT_EQ(engine.status(), Status::Paused);
    EXPECT_EQ(engine.run_for(2), 2u);
    EXPECT_EQ(engine.state(), (SimulationState{Status::Paused, 2, 2, 3}));
    EXPECT_EQ(engine.resume(), 2u);
    EXPECT_EQ(engine.state(), (SimulationState{Status::Completed, 4, 0, 5}));
}

TEST(Lifecycle, HandlerPauseTakesEffectAtEventBoundary) {
    SimulationEngine engine;
    engine.dispatcher().register_handler<TimerInterrupt>([&](auto) {
        EXPECT_EQ(engine.state(), (SimulationState{Status::Running, 3, 0, 1}));
        EXPECT_EQ(engine.log().at(0).outcome, Outcome::Executing);
        engine.pause();
        EXPECT_EQ(engine.status(), Status::Running);
        engine.schedule(engine.now(), IoCompleted{5});
    });
    engine.schedule(3, TimerInterrupt{});
    EXPECT_EQ(engine.run(), 1u);
    EXPECT_EQ(engine.state(), (SimulationState{Status::Paused, 3, 1, 1}));
    EXPECT_EQ(engine.log().at(0).outcome, Outcome::Handled);
    EXPECT_EQ(engine.resume(), 1u);
    EXPECT_EQ(engine.status(), Status::Completed);
}

TEST(Lifecycle, CompletionWinsWhenLastHandlerRequestsPause) {
    SimulationEngine engine;
    engine.dispatcher().register_handler<TimerInterrupt>([&](auto) { engine.pause(); });
    engine.schedule(9, TimerInterrupt{});
    EXPECT_EQ(engine.run(), 1u);
    EXPECT_EQ(engine.status(), Status::Completed);
}

TEST(Lifecycle, ReentrantControlsAreRejectedWithoutCorruptingActiveEvent) {
    SimulationEngine engine;
    engine.dispatcher().register_handler<TimerInterrupt>([&](auto) {
        EXPECT_THROW(engine.initialize(), std::logic_error);
        EXPECT_THROW(engine.reset(), std::logic_error);
        EXPECT_THROW(engine.run(), std::logic_error);
        EXPECT_THROW((void)engine.step(), std::logic_error);
        EXPECT_THROW(engine.resume(), std::logic_error);
        EXPECT_THROW(engine.schedule(engine.now() - 1, IoRequest{2}), std::invalid_argument);
        EXPECT_EQ(engine.status(), Status::Running);
        EXPECT_EQ(engine.schedule(engine.now(), IoCompleted{2}), 2u);
    });
    engine.schedule(10, TimerInterrupt{});
    EXPECT_EQ(engine.run(), 2u);
    EXPECT_EQ(engine.state(), (SimulationState{Status::Completed, 10, 0, 2}));
}

TEST(Lifecycle, ResetWhilePausedClearsRunButKeepsRegistrations) {
    SimulationEngine engine;
    int calls = 0;
    engine.dispatcher().register_handler<TimerInterrupt>([&](auto) { ++calls; });
    engine.schedule(8, TimerInterrupt{});
    engine.schedule(9, TimerInterrupt{});
    ASSERT_TRUE(engine.step());
    engine.reset();
    EXPECT_EQ(engine.state(), (SimulationState{Status::Created, 0, 0, 0}));
    EXPECT_TRUE(engine.history().empty());
    EXPECT_EQ(engine.schedule(0, TimerInterrupt{}), 1u);
    EXPECT_EQ(engine.run(), 1u);
    EXPECT_EQ(calls, 2);
}

TEST(Lifecycle, FailureStopsRunAndPreservesEvidenceUntilReset) {
    SimulationEngine engine;
    engine.dispatcher().register_handler<IoRequest>([&](auto io) {
        engine.schedule(3, IoCompleted{io.pid});
        engine.pause();
        throw std::runtime_error("device failure");
    });
    engine.schedule(1, TimerInterrupt{});
    engine.schedule(2, IoRequest{4});
    engine.schedule(4, TimerInterrupt{});
    EXPECT_THROW(engine.run(), std::runtime_error);
    const auto stopped = engine.state();
    EXPECT_EQ(stopped, (SimulationState{Status::Failed, 2, 2, 2}));
    EXPECT_EQ(engine.log().at(1), (EventRecord{2, {2, 2, IoRequest{4}}, Outcome::Failed}));
    EXPECT_THROW(engine.schedule(5, TimerInterrupt{}), std::logic_error);
    EXPECT_THROW(engine.run(), std::logic_error);
    EXPECT_THROW((void)engine.step(), std::logic_error);
    EXPECT_THROW(engine.resume(), std::logic_error);
    EXPECT_THROW(engine.initialize(), std::logic_error);
    EXPECT_THROW(engine.pause(), std::logic_error);
    EXPECT_EQ(engine.state(), stopped);
    engine.reset();
    EXPECT_TRUE(engine.dispatcher().unregister_handler<IoRequest>());
    engine.schedule(0, IoRequest{1});
    EXPECT_EQ(engine.run(), 1u);
    EXPECT_EQ(engine.state(), (SimulationState{Status::Completed, 0, 0, 1}));
}

TEST(Lifecycle, NonStandardExceptionAlsoFailsClosed) {
    SimulationEngine engine;
    engine.dispatcher().register_handler<TimerInterrupt>([](auto) { throw 42; });
    engine.schedule(0, TimerInterrupt{});
    EXPECT_THROW((void)engine.step(), int);
    EXPECT_EQ(engine.status(), Status::Failed);
    EXPECT_EQ(engine.log().at(0).outcome, Outcome::Failed);
}

TEST(Logging, RecordsOrderSeparatelyFromSequenceAndExposesUnhandled) {
    SimulationEngine engine;
    engine.schedule(9, TimerInterrupt{});
    engine.schedule(7, ProcessArrival{4});
    engine.dispatcher().register_handler<ProcessArrival>([](auto) {});
    engine.run();
    EXPECT_EQ(engine.log().at(0), (EventRecord{1, {7, 2, ProcessArrival{4}}, Outcome::Handled}));
    EXPECT_EQ(engine.log().at(1), (EventRecord{2, {9, 1, TimerInterrupt{}}, Outcome::Unhandled}));
    EXPECT_THROW((void)engine.log().at(2), std::out_of_range);
    const auto saved = engine.log().at(0);
    engine.reset();
    EXPECT_THROW((void)engine.log().at(0), std::out_of_range);
    EXPECT_EQ(saved.event.sequence(), 2u);
}

TEST(Execution, SameTickFollowupsRespectOlderPeersAndPrecedeFutureWork) {
    SimulationEngine engine;
    engine.dispatcher().register_handler<ProcessArrival>([&](auto p) {
        engine.schedule(engine.now(), IoRequest{p.pid});
        engine.schedule(engine.now() + 2, IoCompleted{p.pid});
    });
    engine.schedule(11, TimerInterrupt{});
    engine.schedule(5, ProcessArrival{3});
    engine.schedule(5, TimerInterrupt{});
    ASSERT_EQ(engine.run(), 5u);
    const std::vector<SimulationEvent> expected{
        {5, 2, ProcessArrival{3}}, {5, 3, TimerInterrupt{}}, {5, 4, IoRequest{3}},
        {7, 5, IoCompleted{3}}, {11, 1, TimerInterrupt{}}
    };
    EXPECT_EQ(engine.history(), expected);
}

TEST(Execution, FiniteBudgetBreaksSelfSchedulingLoopAtMaximumTick) {
    SimulationEngine engine;
    const auto last = std::numeric_limits<Tick>::max();
    engine.dispatcher().register_handler<TimerInterrupt>([&](auto) {
        engine.schedule(engine.now(), TimerInterrupt{});
    });
    engine.schedule(last, TimerInterrupt{});
    EXPECT_EQ(engine.run_for(20), 20u);
    EXPECT_EQ(engine.state(), (SimulationState{Status::Paused, last, 1, 20}));
    EXPECT_TRUE(engine.dispatcher().unregister_handler<TimerInterrupt>());
    EXPECT_EQ(engine.resume(), 1u);
    EXPECT_EQ(engine.log().at(20).event.sequence(), 21u);
    EXPECT_EQ(engine.status(), Status::Completed);
}

TEST(Determinism, DynamicWorkloadMatchesAcrossResetStepAndBatches) {
    SimulationEngine engine;
    engine.dispatcher().register_handler<ProcessArrival>([&](auto arrival) {
        engine.schedule(engine.now(), IoRequest{arrival.pid});
    });
    engine.dispatcher().register_handler<IoRequest>([&](auto io) {
        engine.schedule(engine.now() + 2, IoCompleted{io.pid});
    });
    std::vector<EventRecord> reference;
    for (int trial = 0; trial < 12; ++trial) {
        engine.reset();
        engine.initialize();
        for (int pid = 1; pid <= 100; ++pid) {
            engine.schedule((pid * 37) % 11, ProcessArrival{pid});
        }
        if (trial % 3 == 0) {
            ASSERT_EQ(engine.run(), 300u);
        } else if (trial % 3 == 1) {
            for (int i = 0; i < 300; ++i) { ASSERT_TRUE(engine.step()); }
        } else {
            for (int i = 0; i < 42; ++i) { ASSERT_EQ(engine.run_for(7), 7u); }
            ASSERT_EQ(engine.resume(), 6u);
        }
        ASSERT_EQ(engine.state(), (SimulationState{Status::Completed, 12, 0, 300}));
        for (std::size_t i = 0; i < engine.log().size(); ++i) {
            const auto record = engine.log().at(i);
            if (trial == 0) reference.push_back(record);
            ASSERT_EQ(record, reference.at(i));
            ASSERT_EQ(record.event, engine.history().at(i));
        }
    }
}
} // namespace
} // namespace kernelx
