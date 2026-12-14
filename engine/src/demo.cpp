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
    void operator()(kernelx::TimerInterrupt) const { std::cout << "TimerInterrupt"; }
};
}

int main() {
    kernelx::SimulationEngine engine;
    engine.schedule(0, kernelx::ProcessArrival{1});
    engine.schedule(2, kernelx::ProcessArrival{2});
    engine.schedule(5, kernelx::TimerInterrupt{});
    engine.run();
    for (const auto& event : engine.history()) {
        std::cout << "t=" << event.timestamp() << " #" << event.sequence() << ' ';
        std::visit(PrintPayload{}, event.payload());
        std::cout << '\n';
    }
}
