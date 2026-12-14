#pragma once
#include "memory/PageTable.hpp"
#include "memory/Tlb.hpp"

namespace kernelx {
using AddressSpaces = std::map<ProcessId, VirtualAddressSpace>;

// Borrowed nodes are used only within one synchronous access. A retry bypasses the cache.
struct TranslationPath {
    Tlb* cache = nullptr;
    bool demand = false;
    TlbOutcome outcome = TlbOutcome::Bypass;
    PageTableEntry* entry = nullptr;
};

class AddressTranslator {
public:
    [[nodiscard]] static TranslationResult translate(AddressSpaces& spaces, const PhysicalMemory& ram,
        ProcessId pid, VirtualAddress address, AccessType type, Tick now, TranslationPath* path = nullptr);
};
} // namespace kernelx
