#include "debugger/DebuggerController.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <stdexcept>

namespace {
using namespace kernelx;
using Clock = std::chrono::steady_clock;

// Timings are external observations. The simulator only sees integer virtual ticks.
template<class Operation>
double median_us(Operation operation) {
    std::array<double, 5> times{};
    for (auto& time : times) {
        const auto start = Clock::now();
        operation();
        time = std::chrono::duration<double, std::micro>(Clock::now() - start).count();
    }
    std::ranges::sort(times);
    return times[times.size() / 2];
}

void benchmark(std::size_t n, std::size_t interval) {
    MemoryConfig cfg;
    cfg.tlb_capacity = 4;
    cfg.physical_bytes = 512;
    cfg.replacement = ReplacementAlgorithm::Lru;
    ProcessManager seed{Scheduler{SchedulingAlgorithm::RoundRobin, 2}, 1, cfg};
    for (int i = 0; i < 2; ++i) {
        auto pid = seed.create({"worker", 200'000});
        seed.memory().reserve_page(pid, VirtualPage{0});
        seed.memory().reserve_page(pid, VirtualPage{1});
        seed.memory().schedule_access(1, pid, VirtualAddress{42}, AccessType::Write);
        seed.memory().schedule_access(5, pid, VirtualAddress{298}, AccessType::Read);
    }
    DebuggerController session{seed, "benchmark", interval};
    session.run_until(EventPosition{n});
    const auto checkpoints = session.snapshots().list();
    const auto bytes = session.snapshots().bytes();
    const auto first = checkpoints.front().id;
    const auto last = checkpoints.back().id;
    const auto prior = checkpoints.at(checkpoints.size() - 2).id;
    const auto& expected = session.snapshots().get(last).state;
    if (expected.kernel.events.size() != n) throw std::logic_error("missing final checkpoint");
    SimulationSnapshot standalone;
    const double capture = median_us([&] { standalone = StateCodec::capture(session.simulation()); });
    const double diff = median_us([&] {
        if (session.compare(first, last).identical) throw std::logic_error("expected changes");
    });
    const double restore = median_us([&] { session.restore(last); });
    // Seek just before the next checkpoint. Exclude restore from the suffix replay timing.
    std::array<double, 5> samples{};
    for (auto& time : samples) {
        session.restore(prior);
        const auto start = Clock::now();
        session.run_until(EventPosition{n - 1});
        time = std::chrono::duration<double, std::micro>(Clock::now() - start).count();
        if (!session.step_forward() || StateCodec::capture(session.simulation()) != expected) {
            throw std::logic_error("suffix replay mismatch");
        }
    }
    std::ranges::sort(samples);
    const double checkpoint = median_us([&] { (void)session.checkpoint(); });
    session.restore(first);
    const auto start = Clock::now();
    session.run_until(EventPosition{n});
    const double replay = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
    if (standalone != expected || StateCodec::capture(session.simulation()) != expected) {
        throw std::logic_error("full replay mismatch");
    }
    std::cout << n << ',' << interval << ',' << checkpoints.size() << ',' << bytes << ','
              << standalone.new_bytes() << ',' << capture << ',' << checkpoint << ',' << restore << ','
              << samples[2] << ',' << replay << ',' << diff << '\n';
}
} // namespace

int main() try {
    std::cout << std::fixed << std::setprecision(2)
              << "events,interval,checkpoints,retained_bytes,standalone_bytes,capture_us,checkpoint_us,"
                 "restore_us,suffix_us,replay_ms,diff_us\n";
    for (auto n : {1'000u, 10'000u, 100'000u}) {
        for (auto interval : {10u, 50u, 100u}) benchmark(n, interval);
    }
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
