#pragma once
#include "memory/MemoryTypes.hpp"

namespace kernelx {
struct MemoryStatistics {
    std::uint64_t reads = 0;
    std::uint64_t writes = 0;
    std::uint64_t executes = 0;
    std::uint64_t successful = 0;
    std::uint64_t faults = 0;
    std::uint64_t invalid_spaces = 0;
    std::uint64_t invalid_addresses = 0;
    std::uint64_t unmapped = 0;
    std::uint64_t not_present = 0;
    std::uint64_t permission_violations = 0;
    std::uint64_t resolved = 0;
    std::uint64_t exhaustions = 0;
    void record(const TranslationResult& result);
    bool operator==(const MemoryStatistics&) const = default;
};
} // namespace kernelx
