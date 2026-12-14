#include "scheduler/Simulation.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <iostream>
#include <stdexcept>

int main() {
    using namespace kernelx;
    using Clock = std::chrono::steady_clock;
    std::cout << "jobs,policy,events,segments,elapsed_ticks,median_ms\n";
    for (int count : {100, 1000}) {
        Workload jobs;
        Tick demand = 0;
        for (int i = 0; i < count; ++i) {
            jobs.push_back({i % 25, 1 + i % 9, i % 7});
            demand += jobs.back().burst;
        }
        for (auto algorithm : algorithms) {
            const auto reference = simulate(jobs, algorithm, {2, 1});
            if (reference.metrics.cpu != demand) throw std::logic_error("wrong CPU demand");
            std::array<double, 5> samples{};
            for (auto& sample : samples) {
                const auto start = Clock::now();
                const auto result = simulate(jobs, algorithm, {2, 1});
                sample = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
                if (result != reference) throw std::logic_error("inconsistent replay");
            }
            std::ranges::sort(samples);
            std::cout << count << ',' << to_string(algorithm) << ',' << reference.history.size()
                      << ',' << reference.chart.segments.size() << ',' << reference.metrics.elapsed
                      << ',' << samples[samples.size() / 2] << '\n';
        }
    }
}
