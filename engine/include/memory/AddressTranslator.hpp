#pragma once
#include "memory/PageTable.hpp"
#include "memory/PhysicalMemory.hpp"

namespace kernelx {
using AddressSpaces = std::map<ProcessId, VirtualAddressSpace>;

class AddressTranslator {
public:
    [[nodiscard]] static TranslationResult translate(AddressSpaces& spaces, const PhysicalMemory& ram,
        ProcessId pid, VirtualAddress address, AccessType type, Tick now);
};
} // namespace kernelx
