#pragma once
#include "events/SimulationEvent.hpp"
#include "memory/MemoryManager.hpp"
#include <iosfwd>

namespace kernelx {
// Value snapshots remain usable after the experiment's ProcessManager is destroyed.
// Each MemoryEvent.detail indexes details, including for notices sharing a translation.
struct PagingRun {
    MemorySnapshot final_state;
    std::vector<ReferenceRecord> references;
    std::vector<PageFault> faults;
    std::vector<SimulationEvent> events;
    std::vector<MemoryDetail> details;
    bool operator==(const PagingRun&) const = default;
};

[[nodiscard]] ReferenceTrace read_trace(std::istream& input);
[[nodiscard]] ReferenceTrace page_trace(const std::vector<std::uint64_t>& pages, std::uint64_t page_size);
[[nodiscard]] ReferenceTrace belady_trace(std::uint64_t page_size);
[[nodiscard]] PagingRun run_trace(const ReferenceTrace& trace, MemoryConfig config);
[[nodiscard]] std::vector<PagingRun> compare_paging(const ReferenceTrace& trace, MemoryConfig config);
} // namespace kernelx
