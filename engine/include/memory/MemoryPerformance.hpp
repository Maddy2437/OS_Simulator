#pragma once
#include "memory/PageReplacement.hpp"
#include "memory/Tlb.hpp"

namespace kernelx {
struct ReplacementInfo {
    Victim victim;
    FrameOwner incoming;
    ReplacementAlgorithm algorithm;
    bool dirty;
    bool operator==(const ReplacementInfo&) const = default;
};

struct ReferenceRecord {
    PageReference request;
    TlbOutcome tlb;
    TranslationStatus initial;
    TranslationResult result;
    std::optional<ReplacementInfo> replacement{};
    bool operator==(const ReferenceRecord&) const = default;
};

struct MemoryPerformance {
    TlbStatistics tlb;
    std::uint64_t page_references = 0, page_hits = 0, page_faults = 0;
    std::uint64_t loads = 0, evictions = 0, dirty_evictions = 0, write_backs = 0;
    std::uint64_t free_frames = 0, occupied_frames = 0;
    std::uint64_t no_victim = 0, exhausted = 0;
    [[nodiscard]] double fault_rate() const noexcept;
    void record(const ReferenceRecord& reference);
    bool operator==(const MemoryPerformance&) const = default;
};
} // namespace kernelx
