#include "process/ProcessManager.hpp"
#include "scheduler/Simulation.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <iostream>
#include <stdexcept>

namespace {
using namespace kernelx;
using Clock = std::chrono::steady_clock;
using Ms = std::chrono::duration<double, std::milli>;

void check(bool ok) {
    if (!ok)
        throw std::logic_error("benchmark invariant failed");
}

template <class Work> double median(Work work) {
    work();
    std::array<double, 5> samples{};
    for (auto& sample : samples)
        sample = work();
    std::ranges::sort(samples);
    return samples[2];
}

void paging(unsigned pages, unsigned frames) {
    constexpr unsigned n = 10000;
    MemoryPerformance counters{};
    const auto ms = median([&] {
        MemoryConfig config;
        config.physical_bytes = frames * config.page_size;
        config.tlb_capacity = 4;
        config.replacement = ReplacementAlgorithm::Lru;
        ProcessManager os{config};
        auto& vm = os.memory();
        const auto pid = os.create({"stream", 1});
        for (unsigned i = 0; i < pages; ++i)
            vm.reserve_page(pid, VirtualPage{i});
        const auto start = Clock::now();
        for (unsigned i = 0; i < n; ++i) {
            auto address = VirtualAddress{(i % pages) * config.page_size + 255};
            const auto result = i % 2 ? vm.read(pid, address) : vm.write(pid, address);
            check(result.status == TranslationStatus::Success &&
                  result.physical == PhysicalAddress{(i % frames) * config.page_size + 255});
        }
        const auto elapsed = Ms(Clock::now() - start).count();
        counters = vm.performance();
        check(counters.page_references == n && counters.page_faults == (pages > frames ? n : pages));
        check(counters.tlb.hits == (pages > 4 ? 0u : n - pages));
        check(counters.write_backs == (pages > frames ? (n - frames) / 2 : 0u));
        os.run();
        check(vm.tlb().size() == 0 && vm.performance().occupied_frames == 0);
        return elapsed;
    });
    std::cout << pages << ',' << frames << ',' << counters.tlb.hits << ',' << counters.tlb.misses << ','
              << counters.page_faults << ',' << counters.write_backs << ',' << ms << '\n';
}

void schedule(unsigned count, int burst) {
    Workload jobs(count, Job{0, burst});
    std::size_t events = 0, segments = 0;
    const auto ms = median([&] {
        const auto start = Clock::now();
        const auto run = simulate(jobs, SchedulingAlgorithm::RoundRobin, {1, 1});
        const auto elapsed = Ms(Clock::now() - start).count();
        const Tick slices = static_cast<Tick>(count) * burst;
        events = run.history.size();
        segments = run.chart.segments.size();
        check(run.metrics.cpu == slices && run.metrics.completed == count &&
              run.metrics.elapsed == 2 * slices - 1);
        check(segments == static_cast<std::size_t>(2 * slices - 1));
        for (std::size_t i = 0; i < segments; ++i) {
            const auto& s = run.chart.segments[i];
            check(s.start == static_cast<Tick>(i) && s.end == s.start + 1);
            if (i % 2)
                check(s.type == SegmentType::ContextSwitch);
            else
                check(s.pid == ProcessId{static_cast<int>((i / 2) % count) + 1});
        }
        return elapsed;
    });
    std::cout << count << ',' << burst << ',' << events << ',' << segments << ',' << ms << '\n';
}
} // namespace
int main() {
    std::cout << "jobs,burst,events,segments,ms\n";
    schedule(5, 1);
    schedule(100, 14);
    schedule(1000, 14);
    std::cout << "pages,frames,hits,misses,faults,writebacks,ms\n";
    paging(4, 4);
    paging(16, 16);
    paging(16, 4);
}
