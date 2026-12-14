#include "process/ProcessManager.hpp"
#include <iostream>
#include <stdexcept>

namespace {
using namespace kernelx;
void require(bool condition, const char* message) {
    if (!condition) throw std::logic_error(message);
}

void show_address(const TranslationResult& r) {
    std::cout << "P" << number(r.pid) << " VA " << static_cast<std::uint64_t>(r.address)
              << " VPN " << static_cast<std::uint64_t>(r.vpn) << " offset " << r.offset;
    if (r.frame) std::cout << " PFN " << static_cast<std::uint64_t>(*r.frame);
    if (r.physical) std::cout << " PA " << static_cast<std::uint64_t>(*r.physical);
    else std::cout << " no PA";
    std::cout << " " << to_string(r.status) << " t=" << r.at << '\n';
}
} // namespace

int main() try {
    using namespace kernelx;
    ProcessManager os{Scheduler{SchedulingAlgorithm::Fcfs}};
    auto& memory = os.memory();
    const auto a = os.create({"first", 7});
    const auto b = os.create({"second", 8});
    const auto& config = memory.config();
    const VirtualPage vpn{2};
    const VirtualAddress va{2 * config.page_size + 42};
    std::cout << "KERNELX | " << config.page_size << " bytes/page | " << config.frame_count()
              << " frames | " << memory.space(a).table().page_count() << " pages/process\n";
    require(memory.allocate_page(a, vpn, {}, FrameId{5}).frame.has_value(), "first mapping failed");
    require(memory.allocate_page(b, vpn).frame.has_value(), "second mapping failed");
    os.pause_at(2);
    os.run();

    const auto first = memory.read(a, va);
    std::cout << "A  ";
    show_address(first);
    require(first.physical == PhysicalAddress{5 * config.page_size + 42}, "offset changed");

    const auto second = memory.read(b, va);
    std::cout << "B  ";
    show_address(second);
    require(second.physical && first.physical != second.physical, "address spaces overlap");

    const auto miss = memory.read(a, VirtualAddress{7 * config.page_size + 42});
    std::cout << "C  ";
    show_address(miss);
    require(miss.status == TranslationStatus::Unmapped && !miss.physical, "expected unmapped fault");

    memory.protect(a, vpn, {true, false, false});
    const auto denied = memory.write(a, va);
    std::cout << "D  ";
    show_address(denied);
    require(denied.status == TranslationStatus::PermissionDenied && !denied.physical &&
            !memory.space(a).table().at(vpn).dirty, "write protection failed");

    std::uint64_t candidate = 8;
    while (memory.allocate_page(a, VirtualPage{candidate}).status == AllocationStatus::Mapped) ++candidate;
    const auto full = memory.snapshot();
    std::cout << "E  VPN " << candidate << " exhausted | allocated " << full.physical.allocated
              << " free " << full.physical.free << " utilization " << full.physical.utilization << "%\n";
    require(!full.physical.free && !memory.space(a).table().contains(VirtualPage{candidate}),
            "failed allocation changed the table");

    os.terminate(a);
    const auto after = memory.snapshot();
    const auto survivor = memory.read(b, va);
    const auto reused = memory.allocate_page(b, VirtualPage{3});
    require(!memory.has_space(a) && survivor.physical == second.physical && reused.frame.has_value(),
            "cleanup disturbed the survivor");
    std::cout << "F  released " << full.physical.allocated - after.physical.allocated
              << " frames | P2 PA " << static_cast<std::uint64_t>(survivor.physical.value())
              << " | reused PFN " << static_cast<std::uint64_t>(*reused.frame) << '\n';
    os.resume();
    const auto end = memory.snapshot();
    std::size_t faults = 0, violations = 0;
    for (const auto& event : os.kernel().history()) {
        auto kind = memory_kind(event.payload());
        if (kind == MemoryKind::PageFault) ++faults;
        if (kind == MemoryKind::PermissionViolation) ++violations;
    }
    require(faults == end.statistics.faults && violations == end.statistics.permission_violations &&
            end.spaces.empty() && end.physical.free == end.physical.total, "history or cleanup mismatch");
    std::cout << "End t=" << os.kernel().now() << " | successes " << end.statistics.successful
              << " faults " << faults << " permission violations " << violations
              << " | free " << end.physical.free << "/" << end.physical.total << '\n';
} catch (const std::exception& error) {
    std::cerr << "Memory demo failed: " << error.what() << '\n';
    return 1;
}
