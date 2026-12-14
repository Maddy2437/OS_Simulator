#include "events/EventDispatcher.hpp"
#include <gtest/gtest.h>
#include <vector>

namespace kernelx {
TEST(Event, ValidatesIoMetadata) {
    EXPECT_THROW(SimulationEvent(0, 1, IoRequest{0}), std::invalid_argument);
    EXPECT_THROW(SimulationEvent(0, 1, IoCompleted{-1}), std::invalid_argument);
    EXPECT_THROW(SimulationEvent(0, 1, ProcessArrival{}), std::invalid_argument);
    EXPECT_NO_THROW(SimulationEvent(0, 1, IoCompleted{3}));
}

TEST(Dispatcher, RoutesOnlyTheMatchingPayload) {
    EventDispatcher dispatcher;
    std::vector<int> calls;
    dispatcher.register_handler<IoRequest>([&](const IoRequest& io) { calls.push_back(io.pid); });
    dispatcher.register_handler<TimerInterrupt>([&](auto) { calls.push_back(0); });
    dispatcher.register_handler<IoCompleted>([&](auto io) { calls.push_back(-io.pid); });
    EXPECT_TRUE(dispatcher.dispatch({1, 1, IoRequest{7}}));
    EXPECT_TRUE(dispatcher.dispatch({2, 2, TimerInterrupt{}}));
    EXPECT_TRUE(dispatcher.dispatch({3, 3, IoCompleted{7}}));
    EXPECT_EQ(calls, (std::vector<int>{7, 0, -7}));
}

TEST(Dispatcher, MissingOrRemovedHandlerReturnsFalse) {
    EventDispatcher dispatcher;
    const SimulationEvent event(1, 1, ProcessArrival{1});
    EXPECT_FALSE(dispatcher.dispatch(event));
    dispatcher.register_handler<ProcessArrival>([](auto) { FAIL() << "removed handler"; });
    EXPECT_TRUE(dispatcher.unregister_handler<ProcessArrival>());
    EXPECT_FALSE(dispatcher.unregister_handler<ProcessArrival>());
    EXPECT_FALSE(dispatcher.dispatch(event));
}

TEST(Dispatcher, RejectsEmptyAndDuplicateCallbacksWithoutReplacingOriginal) {
    EventDispatcher dispatcher;
    EXPECT_THROW(dispatcher.register_handler<TimerInterrupt>({}), std::invalid_argument);
    int calls = 0;
    dispatcher.register_handler<TimerInterrupt>([&](auto) { ++calls; });
    EXPECT_THROW(dispatcher.register_handler<TimerInterrupt>([](auto) {}), std::logic_error);
    ASSERT_TRUE(dispatcher.dispatch({0, 1, TimerInterrupt{}}));
    EXPECT_EQ(calls, 1);
}

TEST(Dispatcher, SelfRemovalKeepsActiveCallbackAlive) {
    EventDispatcher dispatcher;
    std::vector<int> calls;
    dispatcher.register_handler<ProcessArrival>([&, n = 0](auto) mutable {
        if (++n == 2) { EXPECT_TRUE(dispatcher.unregister_handler<ProcessArrival>()); }
        calls.push_back(n);
    });
    const SimulationEvent event(0, 1, ProcessArrival{4});
    EXPECT_TRUE(dispatcher.dispatch(event));
    EXPECT_TRUE(dispatcher.dispatch(event));
    EXPECT_FALSE(dispatcher.dispatch(event));
    EXPECT_EQ(calls, (std::vector<int>{1, 2}));
}

TEST(Dispatcher, PropagatesHandlerErrors) {
    EventDispatcher dispatcher;
    dispatcher.register_handler<IoRequest>([](auto) { throw std::runtime_error("I/O"); });
    EXPECT_THROW((void)dispatcher.dispatch({1, 1, IoRequest{1}}), std::runtime_error);
}
} // namespace kernelx
