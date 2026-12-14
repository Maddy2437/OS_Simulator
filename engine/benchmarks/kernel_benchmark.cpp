#include "core/SimulationEngine.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <random>
#include <stdexcept>
#include <vector>

namespace {
using namespace kernelx;
using Clock = std::chrono::steady_clock;
using Milliseconds = std::chrono::duration<double, std::milli>;

constexpr std::size_t repetitions = 5;
constexpr unsigned seed = 0x4b58;

struct Workload {
    explicit Workload(std::size_t count) : times(count), order(count) {
        std::mt19937 random(seed);
        for (auto& tick : times) tick = static_cast<Tick>(random() % (count / 4));
        std::iota(order.begin(), order.end(), Sequence{1});
        std::stable_sort(order.begin(), order.end(), [&](Sequence a, Sequence b) {
            return times[a - 1] < times[b - 1];
        });
    }

    std::vector<Tick> times;
    std::vector<Sequence> order;
};

struct Sample {
    double insert_ms;
    double pop_ms;
    double run_ms;
};

Sample measure(const Workload& work) {
    const auto n = work.times.size();
    Sample sample{};
    {
        EventQueue queue;
        std::vector<Sequence> ids(n);
        const auto start = Clock::now();
        for (Tick at : work.times) queue.schedule(at, TimerInterrupt{});
        const auto inserted = Clock::now();
        for (auto& id : ids) id = queue.pop().value().sequence();
        const auto drained = Clock::now();
        sample.insert_ms = Milliseconds(inserted - start).count();
        sample.pop_ms = Milliseconds(drained - inserted).count();
        if (!queue.empty() || ids != work.order) throw std::runtime_error("queue order mismatch");
    }

    std::size_t callbacks = 0;
    SimulationEngine engine;
    engine.initialize();
    engine.dispatcher().register_handler<TimerInterrupt>([&](auto) { ++callbacks; });
    for (Tick at : work.times) engine.schedule(at, TimerInterrupt{});

    const auto start = Clock::now();
    const auto processed = engine.run();
    sample.run_ms = Milliseconds(Clock::now() - start).count();

    // Check every trial even when assertions are compiled out in Release.
    const SimulationState expected{SimulationStatus::Completed, work.times[work.order.back() - 1], 0, n};
    if (processed != n || callbacks != n || engine.state() != expected || sample.run_ms <= 0) {
        throw std::runtime_error("incomplete engine run or insufficient clock resolution");
    }
    for (std::size_t i = 0; i < n; ++i) {
        auto record = engine.log().at(i);
        const auto sequence = work.order[i];
        if (record.event.sequence() != sequence || record.event.timestamp() != work.times[sequence - 1]
            || record.outcome != EventOutcome::Handled || record.order != i + 1) {
            throw std::runtime_error("engine record mismatch");
        }
    }
    return sample;
}

void benchmark(std::size_t count) {
    const Workload work(count);
    measure(work); // Untimed for the report. Prime the allocator and code paths for this size.
    std::array<double, repetitions> inserts{}, pops{}, runs{};
    for (std::size_t i = 0; i < repetitions; ++i) {
        const auto sample = measure(work);
        inserts[i] = sample.insert_ms;
        pops[i] = sample.pop_ms;
        runs[i] = sample.run_ms;
    }
    std::ranges::sort(inserts);
    std::ranges::sort(pops);
    std::ranges::sort(runs);
    constexpr auto mid = repetitions / 2;
    const auto rate = static_cast<double>(count) * 1000.0 / runs[mid];
    std::cout << count << ',' << std::fixed << std::setprecision(6)
              << inserts[mid] << ',' << pops[mid] << ',' << runs[mid] << ','
              << runs.front() << ',' << runs.back() << ',' << std::setprecision(0) << rate << '\n';
}
} // namespace

int main() {
    try {
        std::cout << "events,insert_ms,pop_ms,run_ms,min_run_ms,max_run_ms,events_per_second\n";
        for (std::size_t count : {1'000u, 10'000u, 100'000u, 1'000'000u}) benchmark(count);
    } catch (const std::exception& error) {
        std::cerr << "Benchmark failed: " << error.what() << '\n';
        return 1;
    }
}
