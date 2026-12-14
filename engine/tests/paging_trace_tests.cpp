#include "memory/PagingExperiment.hpp"
#include "process/ProcessManager.hpp"
#include <gtest/gtest.h>
#include <algorithm>
#include <bit>
#include <limits>
#include <sstream>

namespace kernelx {
namespace {
using enum ReplacementAlgorithm;
MemoryConfig experiment(unsigned frames, std::size_t lines = 4) {
    MemoryConfig config;
    config.physical_bytes = config.page_size * frames;
    config.tlb_capacity = lines;
    config.replacement = Fifo;
    return config;
}

TEST(PagingTrace, EmptyRunAndZeroCapacityRatios) {
    for (const auto& run : compare_paging({}, experiment(3, 0))) {
        EXPECT_TRUE(run.references.empty());
        EXPECT_TRUE(run.faults.empty());
        EXPECT_TRUE(run.final_state.spaces.empty());
        EXPECT_EQ(run.final_state.performance.free_frames, 3u);
        EXPECT_DOUBLE_EQ(run.final_state.performance.fault_rate(), 0);
        EXPECT_DOUBLE_EQ(run.final_state.performance.tlb.hit_ratio(), 0);
    }
}

TEST(PagingTrace, FileReplayPreservesPidOffsetsModesAndWriteBackIdentity) {
    std::istringstream file("1 1 554 R\n2 2 554 R\n\n3 1 555 W\n4 2 811 X\n5 1 554 R\n");
    const auto trace = read_trace(file);
    const auto run = run_trace(trace, experiment(2));
    const std::uint64_t expected[] = {42, 298, 43, 43, 298};
    ASSERT_EQ(run.references.size(), 5u);
    for (std::size_t i = 0; i < trace.size(); ++i) {
        const auto& r = run.references[i];
        EXPECT_EQ(r.request, trace[i]);
        EXPECT_EQ(r.result.at, static_cast<Tick>(i + 1));
        EXPECT_EQ(r.result.physical, PhysicalAddress{expected[i]});
    }
    EXPECT_EQ(run.final_state.statistics.reads, 3u);
    EXPECT_EQ(run.final_state.statistics.writes, 1u);
    EXPECT_EQ(run.final_state.statistics.executes, 1u);
    EXPECT_EQ(run.final_state.performance.write_backs, 1u);
    std::size_t writes = 0, accesses = 0;
    for (const auto& e : run.events) {
        if (const auto* notice = std::get_if<MemoryEvent>(&e.payload())) {
            const auto& detail = run.details.at(notice->detail);
            if (notice->kind == MemoryKind::DirtyPageWriteBack) {
                ++writes;
                EXPECT_EQ(e.timestamp(), 4);
                EXPECT_EQ(notice->subject, ProcessId{1});
                EXPECT_EQ(std::get<ReplacementInfo>(detail),
                    (ReplacementInfo{{{ProcessId{1}, VirtualPage{2}}, FrameId{0}},
                                     {ProcessId{2}, VirtualPage{3}}, Fifo, true}));
            }
            if (notice->kind == MemoryKind::MemoryAccess) {
                EXPECT_EQ(std::get<TranslationResult>(detail), run.references.at(accesses).result);
                ++accesses;
            }
        }
    }
    EXPECT_EQ(writes, 1u);
    EXPECT_EQ(accesses, 5u);
}

TEST(PagingTrace, RejectsBadFilesOverflowSparsePidsAndInvalidAddresses) {
    for (const auto* line : {"1 0 1 R", "1 1 -1 R", "1 -1 1 R", "1 1 0 Z", "1 1 0", "1 1 0 R extra",
            "1 1 0 R\n3 1 0 R", "1 1 0 R\n1 2 0 X", "1 1 18446744073709551616 W", "1 1 12a W"}) {
        std::istringstream file(line);
        EXPECT_THROW((void)read_trace(file), std::invalid_argument) << line;
    }
    EXPECT_THROW((void)page_trace({1}, 0), std::invalid_argument);
    EXPECT_THROW((void)page_trace({std::numeric_limits<std::uint64_t>::max()}, 256), std::overflow_error);
    auto trace = page_trace({256}, 256);
    EXPECT_THROW((void)run_trace(trace, experiment(2)), std::out_of_range);
    trace[0] = {1, ProcessId{2}, VirtualAddress{0}};
    EXPECT_THROW((void)run_trace(trace, experiment(2)), std::invalid_argument);
}

TEST(PagingTrace, OptimalStrictReplayGuardsStateAndResets) {
    auto config = experiment(1);
    config.replacement = Optimal;
    const auto trace = page_trace({1, 2}, 256);
    ProcessManager os{config};
    auto& m = os.memory();
    for (int i = 0; i < 2; ++i) {
        auto pid = os.create({"p", 5});
        for (auto page : {VirtualPage{1}, VirtualPage{2}}) m.reserve_page(pid, page);
        const auto before = m.snapshot();
        EXPECT_THROW((void)m.read(pid, trace[0].address), std::invalid_argument);
        m.prepare_trace(trace);
        EXPECT_THROW((void)m.write(pid, trace[0].address), std::invalid_argument);
        EXPECT_THROW((void)m.read(pid, trace[1].address), std::invalid_argument);
        EXPECT_EQ(before, m.snapshot());
        EXPECT_TRUE(m.references().empty());
        EXPECT_EQ(m.read(pid, trace[0].address).resolution, FaultResolution::Loaded);
        EXPECT_THROW(m.finish_trace(), std::logic_error);
        EXPECT_THROW(m.prepare_trace(trace), std::logic_error);
        EXPECT_EQ(m.read(pid, trace[1].address).resolution, FaultResolution::Replaced);
        EXPECT_NO_THROW(m.finish_trace());
        EXPECT_THROW((void)m.read(pid, trace[1].address), std::invalid_argument);
        EXPECT_EQ(m.performance().page_references, 2u);
        os.reset();
    }
}

TEST(PagingTrace, BeladyExactPhysicalFramesVictimsAndFaultCounts) {
    struct Expected {
        unsigned frames;
        ReplacementAlgorithm policy;
        unsigned faults;
        std::string victims; // One digit per replacement, in chronological order.
        std::vector<std::string> states; // VPNs in physical frame order after each reference.
    };
    const Expected cases[] = {
        {3, Fifo, 9, "123412", {"1","12","123","423","413","412","512","512","512","532","534","534"}},
        {4, Fifo, 10, "123451", {"1","12","123","1234","1234","1234","5234","5134","5124","5123","4123","4523"}},
        {3, Lru, 10, "1234512", {"1","12","123","423","413","412","512","512","512","312","342","345"}},
        {4, Lru, 8, "3451", {"1","12","123","1234","1234","1234","1254","1254","1254","1253","1243","5243"}},
        {3, Optimal, 7, "3413", {"1","12","123","124","124","124","125","125","125","325","425","425"}},
        {4, Optimal, 6, "41", {"1","12","123","1234","1234","1234","1235","1235","1235","1235","4235","4235"}}
    };
    const auto trace = belady_trace(256);
    ASSERT_EQ(trace, page_trace({1,2,3,4,1,2,5,1,2,3,4,5}, 256));
    for (const auto& expected : cases) {
        SCOPED_TRACE(std::string(to_string(expected.policy)) + std::to_string(expected.frames));
        auto config = experiment(expected.frames);
        config.replacement = expected.policy;
        const auto run = run_trace(trace, config);
        const auto& stats = run.final_state.performance;
        EXPECT_EQ(stats.page_faults, expected.faults);
        EXPECT_EQ(stats.page_hits, 12 - expected.faults);
        EXPECT_EQ(stats.evictions, expected.victims.size());
        EXPECT_EQ(stats.tlb.invalidations, stats.evictions);
        EXPECT_EQ(stats.dirty_evictions, 0u);
        EXPECT_EQ(stats.loads, expected.faults);
        EXPECT_EQ(run.faults.size(), expected.faults);
        EXPECT_DOUBLE_EQ(stats.fault_rate(), expected.faults / 12.0);
        std::string victims, frames;
        ASSERT_EQ(run.references.size(), trace.size());
        for (std::size_t i = 0; i < trace.size(); ++i) {
            const auto& r = run.references[i];
            const auto digit = static_cast<char>('0' + static_cast<int>(r.result.vpn));
            const auto pos = expected.states[i].find(digit);
            ASSERT_NE(pos, std::string::npos);
            EXPECT_EQ(r.result.physical, PhysicalAddress{pos * 256});
            const bool hit = frames.find(digit) != std::string::npos;
            EXPECT_EQ(r.initial, hit ? TranslationStatus::Success : TranslationStatus::NotPresent);
            EXPECT_EQ(r.tlb, hit ? TlbOutcome::Hit : TlbOutcome::Miss);
            if (r.replacement) {
                const auto& v = r.replacement->victim;
                EXPECT_EQ(v.frame, r.result.frame);
                victims += static_cast<char>('0' + static_cast<int>(v.page.vpn));
                EXPECT_EQ(victims.back(), frames.at(pos));
            }
            if (pos == frames.size()) frames.push_back(digit);
            else frames.at(pos) = digit;
            EXPECT_EQ(frames, expected.states[i]);
        }
        EXPECT_EQ(victims, expected.victims);
    }
}

TEST(PagingTrace, ComparisonIsIndependentRepeatableAndInsensitiveToCacheSize) {
    auto config = experiment(2, 1);
    config.page_size = 64;
    config.physical_bytes = 128;
    auto trace = page_trace({1, 2, 1, 3, 1, 2}, config.page_size);
    trace[2].access = AccessType::Write;
    const auto original = trace;
    const auto runs = compare_paging(trace, config);
    ASSERT_EQ(runs.size(), 3u);
    EXPECT_EQ(runs[0].final_state.performance.page_faults, 5u);
    EXPECT_EQ(runs[1].final_state.performance.page_faults, 4u);
    EXPECT_EQ(runs[2].final_state.performance.page_faults, 4u);
    for (const auto& run : runs) ASSERT_TRUE(run.references.at(3).replacement);
    EXPECT_EQ(runs[0].references[3].replacement->victim.page.vpn, VirtualPage{1});
    EXPECT_EQ(runs[1].references[3].replacement->victim.page.vpn, VirtualPage{2});
    EXPECT_EQ(runs[2].references[3].replacement->victim.page.vpn, VirtualPage{2});
    for (int i = 0; i < 4; ++i) EXPECT_EQ(compare_paging(trace, config), runs);
    for (const auto& run : runs) {
        config.replacement = run.final_state.config.replacement;
        config.tlb_capacity = 1;
        EXPECT_EQ(run, run_trace(trace, config));
        for (auto capacity : {0u, 8u}) {
            config.tlb_capacity = capacity;
            const auto replay = run_trace(trace, config);
            EXPECT_EQ(replay.faults, run.faults);
            EXPECT_EQ(replay.final_state.spaces, run.final_state.spaces);
            EXPECT_EQ(replay.final_state.physical, run.final_state.physical);
            EXPECT_EQ(replay.final_state.performance.tlb.lookups, capacity ? trace.size() : 0);
            for (std::size_t i = 0; i < trace.size(); ++i) {
                EXPECT_EQ(replay.references[i].replacement, run.references[i].replacement);
                EXPECT_EQ(replay.references[i].result, run.references[i].result);
            }
        }
    }
    EXPECT_EQ(original, trace);
}

TEST(PagingTrace, LongRepeatedWorkingSetSeparatesCacheMissesFromFaults) {
    std::vector<std::uint64_t> pages;
    for (unsigned i = 0; i < 4096; ++i) pages.push_back(i % 8);
    for (const auto& run : compare_paging(page_trace(pages, 256), experiment(8, 4))) {
        const auto& stats = run.final_state.performance;
        EXPECT_EQ(stats.page_faults, 8u);
        EXPECT_EQ(stats.page_hits, 4088u);
        EXPECT_EQ(stats.evictions, 0u);
        EXPECT_EQ(stats.tlb.lookups, 4096u);
        EXPECT_EQ(stats.tlb.misses, 4096u);
        EXPECT_EQ(stats.tlb.evictions, 4092u);
        EXPECT_EQ(stats.tlb.invalidations, 0u);
        EXPECT_EQ(run.events.back().timestamp(), 4096);
        EXPECT_EQ(run.references.back().result.physical, PhysicalAddress{1792});
    }
}

// Independent lower bound for two frames. Branch over every possible eviction,
// without using the production policy's next-use rule or any engine metadata.
unsigned minimum_faults(const std::vector<std::uint64_t>& pages, std::size_t index, unsigned mask) {
    if (index == pages.size()) return 0;
    const auto bit = 1u << pages[index];
    if (mask & bit) return minimum_faults(pages, index + 1, mask);
    if (std::popcount(mask) < 2) return 1 + minimum_faults(pages, index + 1, mask | bit);
    unsigned best = std::numeric_limits<unsigned>::max();
    for (auto candidates = mask; candidates; candidates &= candidates - 1) {
        const auto removed = 1u << std::countr_zero(candidates);
        best = std::min(best, minimum_faults(pages, index + 1, (mask ^ removed) | bit));
    }
    return 1 + best;
}

TEST(PagingTrace, OptimalMatchesExhaustiveMinimumForAllSixStepThreePageStrings) {
    auto config = experiment(2);
    config.replacement = Optimal;
    for (unsigned code = 0; code < 729; ++code) {
        auto value = code;
        std::vector<std::uint64_t> pages(6);
        for (auto& page : pages) {
            page = value % 3;
            value /= 3;
        }
        const auto run = run_trace(page_trace(pages, 256), config);
        ASSERT_EQ(run.final_state.performance.page_faults, minimum_faults(pages, 0, 0)) << code;
    }
}
} // namespace
} // namespace kernelx
