#include "process/ProcessManager.hpp"
#include <iomanip>
#include <iostream>

namespace {
using namespace kernelx;
struct PrintEvent {
    void operator()(const ProcessEvent& e) const {
        std::cout << to_string(e.kind) << " P" << number(e.pid);
        if (auto related = e.related()) std::cout << " (related P" << number(*related) << ')';
    }
    void operator()(ProcessArrival e) const { std::cout << "ProcessArrival P" << e.pid; }
    void operator()(MemoryEvent e) const { std::cout << to_string(e.kind); }
    void operator()(SchedulingPoint) const { std::cout << "SchedulingPoint"; }
    void operator()(QuantumExpired e) const {
        std::cout << "QuantumExpired P" << number(e.pid);
    }
    void operator()(TimerInterrupt) const { std::cout << "TimerInterrupt"; }
    void operator()(IoRequest e) const { std::cout << "IoRequest P" << e.pid; }
    void operator()(IoCompleted e) const { std::cout << "IoCompleted P" << e.pid; }
    void operator()(CpuDispatch e) const { std::cout << "CpuDispatch P" << number(e.pid); }
    void operator()(CpuSliceEnded e) const { std::cout << "CpuSliceEnded P" << number(e.pid); }
    void operator()(ContextSwitchCompleted e) const {
        std::cout << "ContextSwitchCompleted P" << number(e.pid);
    }
};
} // namespace

int main() {
    using namespace kernelx;
    ProcessManager os(1);
    os.create({"P1", 6, 0, 0, IoPlan{2, 3}}, 0);
    os.create({"P2", 4}, 1);
    os.create({"P3", 5}, 3);
    os.run();
    std::cout << "One CPU, temporary FIFO selection, switch cost " << os.cpu().overhead() << "\n";
    for (const auto& event : os.kernel().history()) {
        std::cout << "t=" << std::setw(2) << event.timestamp() << "  #" << std::setw(2)
                  << event.sequence() << "  ";
        std::visit(PrintEvent{}, event.payload());
        std::cout << '\n';
    }
    std::cout << "\nCPU intervals [start,end)\n";
    for (const auto& slice : os.cpu().slices()) {
        std::cout << os.get(slice.pid).program.name << " [" << slice.start << ',' << slice.end
                  << ")  PC " << slice.pc_start << " -> " << slice.pc_end << '\n';
    }
    std::cout << "\nPID  Name  State       Arrival  CPU  Left  Wait  Finish  Turnaround\n";
    for (const auto& [id, p] : os.table().entries()) {
        std::cout << std::left << std::setw(5) << number(id) << std::setw(6) << p.program.name
                  << std::setw(12) << to_string(p.state) << std::setw(9) << p.arrival
                  << std::setw(5) << p.cpu_time << std::setw(6) << p.remaining
                  << std::setw(6) << p.waiting_time << std::setw(8) << p.completion.value()
                  << p.turnaround().value() << '\n';
    }
    std::cout << to_string(os.kernel().status()) << " at tick " << os.kernel().now() << '\n';
}
