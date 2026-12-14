#include "memory/PageReplacement.hpp"
#include <gtest/gtest.h>

namespace kernelx {
namespace {
using enum ReplacementAlgorithm;
constexpr auto global = ReplacementScope::Global;
constexpr FrameOwner one{ProcessId{1}, VirtualPage{1}}, two{ProcessId{2}, VirtualPage{1}};
constexpr FrameOwner three{one.pid, VirtualPage{3}};
const ReferenceTrace future{{1, one.pid, VirtualAddress{768}}, {2, two.pid, VirtualAddress{256}},
                            {3, one.pid, VirtualAddress{256}}};

TEST(PagingPolicy, ResidencyOrderAndRecencyDifferEvenAtOneTick) {
    for (auto algorithm : {Fifo, Lru}) {
        FrameAllocator frames(2);
        PageReplacementManager policy(algorithm);
        for (int repeat = 0; repeat < 3; ++repeat) {
            frames.reset();
            policy.reset();
            EXPECT_FALSE(policy.victim(frames, one.pid, global));
            ASSERT_EQ(frames.acquire(one, FrameId{1}), FrameId{1});
            policy.loaded(one);
            ASSERT_EQ(frames.acquire(two), FrameId{0});
            policy.loaded(two);
            EXPECT_EQ(policy.victim(frames, one.pid, global)->page, one);
            policy.referenced(one);
            policy.referenced(one);
            const auto v = policy.victim(frames, one.pid, global).value();
            EXPECT_EQ(v.page, algorithm == Fifo ? one : two);
            frames.release(v.frame, v.page);
            policy.removed(v.page);
            ASSERT_EQ(frames.acquire(three), v.frame);
            policy.loaded(three);
            EXPECT_NE(policy.victim(frames, one.pid, global)->page, three);
        }
    }
}

TEST(PagingPolicy, LocalCandidatesEnforceEligibility) {
    FrameAllocator frames(1);
    PageReplacementManager policy(Fifo);
    ASSERT_TRUE(frames.acquire(one));
    policy.loaded(one);
    EXPECT_FALSE(policy.victim(frames, two.pid, ReplacementScope::Local));
    EXPECT_EQ(policy.victim(frames, two.pid, global)->page, one);
}

TEST(PagingPolicy, OptimalUsesNextProcessAwareOccurrenceAndLowestFrameForNever) {
    FrameAllocator frames(2);
    PageReplacementManager policy(Optimal);
    ASSERT_EQ(frames.acquire(two), FrameId{0});
    ASSERT_EQ(frames.acquire(one), FrameId{1});
    for (int i = 0; i < 3; ++i) {
        policy.reset();
        policy.loaded(one);
        policy.loaded(two);
        policy.prepare(future, 256);
        policy.advance(future[0]);
        EXPECT_EQ(policy.victim(frames, one.pid, global)->page, one);
        policy.advance(future[1]);
        EXPECT_EQ(policy.victim(frames, one.pid, global)->page, two);
        policy.advance(future[2]);
        EXPECT_EQ(policy.victim(frames, one.pid, global)->frame, FrameId{0});
        EXPECT_NO_THROW(policy.finish());
    }
}

TEST(PagingPolicy, OptimalRejectsMissingMalformedMismatchedAndIncompleteInput) {
    PageReplacementManager policy(Optimal);
    EXPECT_THROW(policy.advance(future[0]), std::invalid_argument);
    for (int bad = 0; bad < 3; ++bad) {
        auto malformed = future;
        if (bad == 0) malformed[0].sequence = 2;
        if (bad == 1) malformed[1].pid = ProcessId{};
        if (bad == 2) malformed[1].access = static_cast<AccessType>(42);
        EXPECT_THROW(policy.prepare(malformed, 256), std::invalid_argument);
    }
    policy.prepare(future, 256);
    EXPECT_THROW(policy.advance(future[1]), std::invalid_argument);
    policy.advance(future[0]);
    EXPECT_THROW(policy.finish(), std::logic_error);
    policy.advance(future[1]);
    policy.advance(future[2]);
    EXPECT_THROW(policy.advance(future[0]), std::invalid_argument);
}
} // namespace
} // namespace kernelx
