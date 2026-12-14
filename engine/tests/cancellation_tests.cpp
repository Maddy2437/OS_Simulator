#include "core/SimulationEngine.hpp"
#include <gtest/gtest.h>

namespace kernelx {
TEST(Cancellation, RetainsTimeAndStableTiesWithoutReusingIds) {
    SimulationEngine engine;
    const auto late = engine.schedule(100, TimerInterrupt{});
    engine.schedule(1, ProcessArrival{1});
    const auto middle = engine.schedule(1, ProcessArrival{2});
    engine.schedule(1, ProcessArrival{3});
    EXPECT_TRUE(engine.cancel(middle));
    EXPECT_FALSE(engine.cancel(middle));
    EXPECT_TRUE(engine.cancel(late));
    EXPECT_EQ(engine.schedule(1, ProcessArrival{4}), 5u);
    ASSERT_EQ(engine.run(), 3u);
    EXPECT_EQ(engine.now(), 1);
    EXPECT_EQ(engine.history()[0].sequence(), 2u);
    EXPECT_EQ(engine.history()[1].sequence(), 4u);
    EXPECT_EQ(engine.history()[2].sequence(), 5u);
    EXPECT_FALSE(engine.cancel(2));
}

TEST(Cancellation, LastPendingEventCompletesPausedEngine) {
    SimulationEngine engine;
    engine.schedule(0, TimerInterrupt{});
    auto id = engine.schedule(10, TimerInterrupt{});
    ASSERT_TRUE(engine.step());
    EXPECT_TRUE(engine.cancel(id));
    EXPECT_EQ(engine.status(), SimulationStatus::Completed);
    EXPECT_EQ(engine.now(), 0);
    EXPECT_EQ(engine.run(), 0u);
}

TEST(Cancellation, InHandlerOnlyPendingWorkCanBeRemoved) {
    SimulationEngine engine;
    const auto first = engine.schedule(1, TimerInterrupt{});
    const auto second = engine.schedule(2, TimerInterrupt{});
    engine.dispatcher().register_handler<TimerInterrupt>([&](auto) {
        EXPECT_FALSE(engine.cancel(first));
        EXPECT_TRUE(engine.cancel(second));
        EXPECT_EQ(engine.status(), SimulationStatus::Running);
        engine.schedule(1, ProcessArrival{4});
    });
    EXPECT_EQ(engine.run(), 2u);
    EXPECT_EQ(engine.now(), 1);
}
} // namespace kernelx
