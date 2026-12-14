#include "debugger/DebuggerController.hpp"
#include "scheduler/SchedulingMetrics.hpp"
#include <iostream>
#include <stdexcept>

namespace {
using namespace kernelx;

void check(bool value, const char* message) {
    if (!value) throw std::logic_error(message);
}

void print_position(const DebuggerController& debugger) {
    const auto& os = debugger.simulation();
    const auto stats = os.memory().performance();
    std::cout << "branch=" << static_cast<std::uint64_t>(debugger.active_branch())
              << " event=" << count(debugger.position()) << " tick=" << os.kernel().now()
              << " pending=" << os.kernel().pending() << " processes=" << os.table().size()
              << " frames=" << stats.occupied_frames << " faults=" << stats.page_faults
              << " TLB hits=" << stats.tlb.hits << " misses=" << stats.tlb.misses
              << " evictions=" << stats.evictions << " write-backs=" << stats.write_backs << '\n';
}
} // namespace

int main() try {
    using namespace kernelx;
    MemoryConfig cfg;
    cfg.physical_bytes = 2 * cfg.page_size;
    cfg.tlb_capacity = 2;
    cfg.replacement = ReplacementAlgorithm::Fifo;
    ProcessManager scenario{Scheduler{SchedulingAlgorithm::RoundRobin, 2}, 1, cfg};
    const auto p = scenario.create({"reader", 7, 1, 0, IoPlan{2, 4}});
    const auto q = scenario.create({"worker", 6, 2});
    auto& vm = scenario.memory();
    vm.reserve_page(p, VirtualPage{0});
    vm.reserve_page(q, VirtualPage{0});
    vm.reserve_page(q, VirtualPage{1});
    vm.schedule_access(1, p, VirtualAddress{42}, AccessType::Write);
    vm.schedule_access(2, q, VirtualAddress{42}, AccessType::Read);
    vm.schedule_access(3, p, VirtualAddress{43}, AccessType::Read);
    vm.schedule_access(4, q, VirtualAddress{298}, AccessType::Write);
    vm.schedule_access(5, p, VirtualAddress{42}, AccessType::Read);
    vm.schedule_access(6, q, VirtualAddress{298}, AccessType::Read);

    DebuggerController d{scenario, "two-process-io", 10};
    const auto original = d.active_branch();
    d.run_until_time(1);
    const auto early = d.checkpoint();
    d.run_until_time(3);
    const auto middle = d.checkpoint();
    check(d.simulation().get(p).state == ProcessState::Blocked, "expected I/O wait");
    d.run_until_time(4);
    const auto late = d.checkpoint();
    d.run();
    const auto final = StateCodec::capture(d.simulation());
    const auto chart = gantt_chart(d.simulation());
    const auto final_history = d.history().entries();
    std::cout << "Original  ";
    print_position(d);

    d.restore(middle);
    check(StateCodec::capture(d.simulation()) == d.snapshots().get(middle).state, "restore mismatch");
    std::cout << "A  Restored exact intermediate state  ";
    print_position(d);

    const auto before = StateCodec::capture(d.simulation());
    check(d.step_forward(), "expected an access");
    std::cout << "B  After the next request  ";
    print_position(d);
    check(d.step_backward() && StateCodec::capture(d.simulation()) == before, "undo mismatch");
    std::cout << "   After stepping back  ";
    print_position(d);

    d.restore(early);
    d.run();
    check(StateCodec::capture(d.simulation()) == final && gantt_chart(d.simulation()) == chart &&
          d.history().entries() == final_history, "divergent replay");
    std::cout << "C  Identical state, Gantt chart and history after "
              << count(d.position()) - count(d.snapshots().get(early).metadata.position) << " replayed events  ";
    print_position(d);

    const auto delta = d.compare(early, late);
    std::cout << "D  Ticks " << delta.kernel.before.now << " -> " << delta.kernel.after.now << '\n';
    for (const auto& [pid, edit] : delta.processes) {
        if (edit.before && edit.after) {
            std::cout << "   P" << number(pid) << " " << to_string(edit.before->state) << " -> "
                      << to_string(edit.after->state) << ", remaining " << edit.before->remaining
                      << " -> " << edit.after->remaining << '\n';
        }
    }
    std::cout << "   switches " << delta.switches.before << " -> " << delta.switches.after
              << ", changed frames=" << delta.frames.size() << ", changed pages=" << delta.pages.size()
              << ", changed TLB entries=" << delta.translations.size()
              << ", additional faults=" << delta.faults.added.size() << '\n';

    d.restore(middle);
    const auto child = d.branch("extra job", AddJob{{"extra", 3}});
    d.run();
    check(child != original && d.simulation().table().size() == final.processes.size() + 1, "branch mismatch");
    std::cout << "E  Added a three-tick job  ";
    print_position(d);
    d.select_branch(original);
    check(StateCodec::capture(d.simulation()) == final && d.history().entries() == final_history, "lost parent");
    std::cout << "   Original branch preserved  ";
    print_position(d);
    std::cout << "All five experiments passed.\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << "Debugger demo failed: " << error.what() << '\n';
    return 1;
}
