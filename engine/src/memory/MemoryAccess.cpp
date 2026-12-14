#include "memory/MemoryManager.hpp"
#include "core/SimulationEngine.hpp"
#include <stdexcept>

namespace kernelx {
void MemoryManager::schedule_access(Tick at, ProcessId pid, VirtualAddress address, AccessType type) {
    check();
    if (number(pid) <= 0 || at < engine_.now() ||
        (type != AccessType::Read && type != AccessType::Write && type != AccessType::Execute)) {
        throw std::invalid_argument("invalid scheduled memory access");
    }
    const auto index = static_cast<std::uint32_t>(details_.size());
    details_.emplace_back(AccessRequest{address, type});
    try {
        engine_.schedule(at, MemoryEvent{pid, index, MemoryKind::AccessRequested});
    } catch (...) {
        details_.pop_back();
        throw;
    }
}

void MemoryManager::flush_tlb() {
    check();
    for (const auto& old : tlb_.flush()) publish(old.page.pid, MemoryKind::TlbInvalidated, old);
}

void MemoryManager::invalidate_tlb(ProcessId pid) {
    check();
    for (const auto& old : tlb_.invalidate_space(pid)) publish(pid, MemoryKind::TlbInvalidated, old);
}

void MemoryManager::invalidate_tlb(ProcessId pid, VirtualPage vpn) {
    check();
    if (auto old = tlb_.invalidate({pid, vpn})) publish(pid, MemoryKind::TlbInvalidated, *old);
}

void MemoryManager::cache_translation(const TranslationResult& result, PageTableEntry& entry) {
    if (auto old = tlb_.insert({result.pid, result.vpn}, entry)) {
        publish(old->page.pid, MemoryKind::TlbEntryEvicted, *old);
    }
    publish(result.pid, MemoryKind::TlbEntryInserted, PageChange{result.vpn, entry});
}

void MemoryManager::prepare_trace(const ReferenceTrace& trace) {
    check();
    if (!references_.empty()) throw std::logic_error("trace must start before the first access");
    validate_trace(trace);
    replacement_.prepare(trace, config_.page_size);
}

void MemoryManager::finish_trace() const { replacement_.finish(); }

MemoryPerformance MemoryManager::performance() const {
    auto result = performance_;
    result.tlb = tlb_.statistics();
    result.occupied_frames = ram_.frames_.owners().size();
    result.free_frames = ram_.frames_.count() - result.occupied_frames;
    return result;
}

void MemoryManager::report_fault(const TranslationResult& result, std::uint32_t index) {
    faults_.push_back(result.fault().value());
    engine_.schedule(result.at, MemoryEvent{result.pid, index, MemoryKind::PageFault});
    if (result.status == TranslationStatus::PermissionDenied) {
        engine_.schedule(result.at, MemoryEvent{result.pid, index, MemoryKind::PermissionViolation});
    }
}

TranslationResult MemoryManager::access(ProcessId pid, VirtualAddress address, AccessType type) {
    check();
    const PageReference request{references_.size() + 1, pid, address, type};
    replacement_.advance(request);
    TranslationPath path{&tlb_, config_.demand()};
    const auto initial = AddressTranslator::translate(spaces_, ram_, pid, address, type, engine_.now(), &path);
    ReferenceRecord record{request, path.outcome, initial.status, initial};
    const bool eligible = initial.status == TranslationStatus::Success ||
                          initial.status == TranslationStatus::NotPresent;
    if (tracing() && eligible) publish(pid, MemoryKind::PageReference, request);
    if (path.outcome != TlbOutcome::Bypass) {
        const auto kind = path.outcome == TlbOutcome::Hit ? MemoryKind::TlbHit : MemoryKind::TlbMiss;
        publish(pid, kind, initial);
    }

    const bool demand_fault = initial.status == TranslationStatus::NotPresent && config_.demand();
    if (demand_fault) {
        faults_.push_back(initial.fault().value());
        publish(pid, MemoryKind::PageFault, initial);
        const auto resolution = handle_fault(record);
        record.result.resolution = resolution;
        if (resolution == FaultResolution::Loaded || resolution == FaultResolution::Replaced) {
            // The original miss is the only TLB lookup for this logical reference.
            TranslationPath retry{};
            auto completed = AddressTranslator::translate(spaces_, ram_, pid, address, type, initial.at, &retry);
            if (!completed.physical) throw std::logic_error("demand load did not resolve the page");
            completed.resolution = resolution;
            record.result = completed;
            path.entry = retry.entry;
        }
    }
    if (record.result.physical) {
        replacement_.referenced({pid, initial.vpn});
        if (path.outcome == TlbOutcome::Miss) cache_translation(record.result, *path.entry);
    }
    const auto index = publish(pid, MemoryKind::MemoryAccess, record.result);
    if (!demand_fault && initial.fault()) report_fault(initial, index);
    stats_.record(record.result);
    performance_.record(record);
    references_.push_back(record);
    return record.result;
}
} // namespace kernelx
