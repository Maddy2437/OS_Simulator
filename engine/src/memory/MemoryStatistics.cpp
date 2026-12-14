#include "memory/MemoryStatistics.hpp"

namespace kernelx {
void MemoryStatistics::record(const TranslationResult& result) {
    switch (result.access) {
    case AccessType::Read: ++reads; break;
    case AccessType::Write: ++writes; break;
    case AccessType::Execute: ++executes; break;
    }
    using enum TranslationStatus;
    switch (result.status) {
    case Success:
        ++successful;
        if (result.resolution != FaultResolution::None) {
            ++resolved;
            ++not_present;
            ++faults;
        }
        return;
    case InvalidSpace: ++invalid_spaces; break;
    case InvalidAddress: ++invalid_addresses; break;
    case Unmapped: ++unmapped; break;
    case NotPresent: ++not_present; break;
    case PermissionDenied: ++permission_violations; break;
    }
    ++faults;
}
} // namespace kernelx
