#include "memory/MemoryPerformance.hpp"

namespace kernelx {
double MemoryPerformance::fault_rate() const noexcept {
    return page_references ? static_cast<double>(page_faults) / static_cast<double>(page_references) : 0;
}

void MemoryPerformance::record(const ReferenceRecord& reference) {
    if (reference.initial == TranslationStatus::Success) ++page_hits;
    else if (reference.initial == TranslationStatus::NotPresent) ++page_faults;
    else return;
    ++page_references;
    if (reference.result.resolution == FaultResolution::Exhausted) ++exhausted;
    if (reference.result.resolution == FaultResolution::NoEligibleVictim) ++no_victim;
    if (reference.replacement) {
        ++evictions;
        if (reference.replacement->dirty) {
            ++dirty_evictions;
            ++write_backs;
        }
    }
}
} // namespace kernelx
