#include "core/SimulationEngine.hpp"
#include <iostream>

namespace {
struct PrintPayload {
    void operator()(kernelx::ProcessArrival arrival) const {
        std::cout << "ProcessArrival(P" << arrival.pid << ')';
    }
    void operator()(kernelx::IoRequest request) const {
        std::cout << "IoRequest(P" << request.pid << ')';
    }
    void operator()(kernelx::IoCompleted completion) const {
        std::cout << "IoCompleted(P" << completion.pid << ')';
    }
    void operator()(const kernelx::ProcessEvent& event) const { std::cout << to_string(event.kind); }
    void operator()(kernelx::ContextSwitchCompleted) const { std::cout << "ContextSwitchCompleted"; }
    void operator()(kernelx::CpuDispatch) const { std::cout << "CpuDispatch"; }
    void operator()(kernelx::CpuSliceEnded) const { std::cout << "CpuSliceEnded"; }
    void operator()(kernelx::MemoryEvent e) const { std::cout << to_string(e.kind); }
    void operator()(kernelx::SchedulingPoint) const { std::cout << "SchedulingPoint"; }
    void operator()(kernelx::QuantumExpired e) const {
        std::cout << "QuantumExpired P" << kernelx::number(e.pid);
    }
    void operator()(kernelx::TimerInterrupt) const { std::cout << "TimerInterrupt"; }
};
}

int main() {
    using namespace kernelx;
    SimulationEngine engine;
    engine.initialize();
    engine.dispatcher().register_handler<ProcessArrival>([&](auto arrival) {
        if (arrival.pid == 1) engine.schedule(engine.now() + 3, IoRequest{arrival.pid});
    });
    engine.dispatcher().register_handler<IoRequest>([&](auto request) {
        engine.schedule(engine.now() + 5, IoCompleted{request.pid});
    });
    std::size_t completions = 0;
    engine.dispatcher().register_handler<IoCompleted>([&](auto) { ++completions; });
    engine.dispatcher().register_handler<TimerInterrupt>([&](auto) {
        if (engine.now() == 5) engine.pause();
    });

    // Intentionally out of time order. The timer at 8 must precede the generated completion.
    engine.schedule(8, TimerInterrupt{});
    engine.schedule(5, TimerInterrupt{});
    engine.schedule(0, ProcessArrival{1});
    engine.schedule(2, ProcessArrival{2});
    engine.run();
    if (engine.status() == SimulationStatus::Paused) {
        std::cout << to_string(engine.status()) << " at t=" << engine.now()
                  << " with " << engine.pending() << " pending\n";
        engine.resume();
    }

    for (std::size_t i = 0; i < engine.log().size(); ++i) {
        const auto record = engine.log().at(i);
        std::cout << record.order << " t=" << record.event.timestamp()
                  << " #" << record.event.sequence() << ' ';
        std::visit(PrintPayload{}, record.event.payload());
        std::cout << " [" << to_string(record.outcome) << "]\n";
    }
    const auto state = engine.state();
    std::cout << to_string(state.status) << " at t=" << state.now
              << " with " << state.attempts << " events and " << completions << " I/O completion(s)\n";
}
