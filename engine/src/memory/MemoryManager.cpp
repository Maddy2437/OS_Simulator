#include "memory/MemoryManager.hpp"
#include "core/SimulationEngine.hpp"
#include <limits>
#include <stdexcept>
#include <utility>

namespace kernelx {
MemoryManager::MemoryManager(SimulationEngine& engine, MemoryConfig config)
    : engine_(engine), config_(config), ram_(config) {}

void MemoryManager::check() const {
    if (engine_.status() == SimulationStatus::Failed) throw std::logic_error("reset failed simulation");
    if (details_.size() >= std::numeric_limits<std::uint32_t>::max()) {
        throw std::length_error("memory detail index exhausted");
    }
}

std::uint32_t MemoryManager::publish(ProcessId pid, MemoryKind kind, MemoryDetail detail) {
    check();
    const auto index = static_cast<std::uint32_t>(details_.size());
    details_.push_back(std::move(detail));
    engine_.schedule(engine_.now(), MemoryEvent{pid, index, kind});
    return index;
}

MemoryKind MemoryManager::create_space(ProcessId pid, std::uint64_t bytes) {
    if (!spaces_.try_emplace(pid, pid, config_, bytes).second) throw std::logic_error("duplicate space");
    return MemoryKind::AddressSpaceCreated;
}

MemoryKind MemoryManager::destroy_space(ProcessId pid) {
    const auto& entries = space(pid).table().entries();
    while (!entries.empty()) free_page(pid, entries.begin()->first);
    spaces_.erase(pid);
    return MemoryKind::AddressSpaceDestroyed;
}

void MemoryManager::replace_space(ProcessId pid, std::uint64_t bytes) {
    const auto old_limit = space(pid).limit_;
    const auto removed = destroy_space(pid);
    publish(pid, removed, SpaceChange{old_limit});
    const auto created = create_space(pid, bytes);
    publish(pid, created, SpaceChange{space(pid).limit_});
}

void MemoryManager::reset() {
    spaces_.clear();
    ram_.frames_.reset();
    stats_ = {};
    faults_.clear();
    details_.clear();
}

void MemoryManager::reserve_page(ProcessId pid, VirtualPage vpn, Permissions permissions) {
    check();
    auto& table = spaces_.at(pid).table_;
    table.reserve(vpn, permissions);
    publish(pid, MemoryKind::PageAllocated, PageChange{vpn, table.at(vpn)});
}

AllocationResult MemoryManager::map_page(ProcessId pid, VirtualPage vpn, std::optional<FrameId> requested) {
    return bind(pid, vpn, requested, {});
}

AllocationResult MemoryManager::allocate_page(ProcessId pid, VirtualPage vpn, Permissions permissions,
                                               std::optional<FrameId> requested) {
    return bind(pid, vpn, requested, permissions);
}

AllocationResult MemoryManager::bind(ProcessId pid, VirtualPage vpn, std::optional<FrameId> requested,
                                      std::optional<Permissions> fresh) {
    check();
    auto& table = spaces_.at(pid).table_;
    if (fresh && table.contains(vpn)) throw std::logic_error("duplicate virtual allocation");
    if (!fresh && table.at(vpn).present()) throw std::logic_error("page already resident");
    const FrameOwner owner{pid, vpn};
    const auto frame = ram_.frames_.acquire(owner, requested);
    if (!frame) {
        ++stats_.exhaustions;
        return {AllocationStatus::Exhausted, {}};
    }
    // Reserve only after a frame is available. A failed reservation cannot strand the frame.
    try {
        if (fresh) table.reserve(vpn, *fresh);
        table.map(vpn, *frame);
    } catch (...) {
        ram_.frames_.release(*frame, owner);
        throw;
    }
    if (fresh) publish(pid, MemoryKind::PageAllocated, PageChange{vpn, PageTableEntry{{}, *fresh}});
    publish(pid, MemoryKind::PageMapped, PageChange{vpn, table.at(vpn)});
    return {AllocationStatus::Mapped, frame};
}

void MemoryManager::unmap_page(ProcessId pid, VirtualPage vpn) {
    check();
    auto& table = spaces_.at(pid).table_;
    const auto old = table.at(vpn);
    if (!old.frame) throw std::logic_error("page not resident");
    ram_.frames_.release(*old.frame, {pid, vpn});
    table.unmap(vpn);
    publish(pid, MemoryKind::PageUnmapped, PageChange{vpn, old});
}

void MemoryManager::free_page(ProcessId pid, VirtualPage vpn) {
    check();
    auto& table = spaces_.at(pid).table_;
    if (table.at(vpn).present()) unmap_page(pid, vpn);
    const auto old = table.at(vpn);
    table.release(vpn);
    publish(pid, MemoryKind::PageFreed, PageChange{vpn, old});
}

void MemoryManager::protect(ProcessId pid, VirtualPage vpn, Permissions permissions) {
    check();
    auto& table = spaces_.at(pid).table_;
    table.protect(vpn, permissions);
    publish(pid, MemoryKind::PermissionsChanged, PageChange{vpn, table.at(vpn)});
}

TranslationResult MemoryManager::access(ProcessId pid, VirtualAddress address, AccessType type) {
    check();
    const auto now = engine_.now();
    const auto result = AddressTranslator::translate(spaces_, ram_, pid, address, type, now);
    stats_.record(result);
    const auto index = publish(pid, MemoryKind::MemoryAccess, result);
    if (const auto fault = result.fault()) {
        faults_.push_back(*fault);
        engine_.schedule(now, MemoryEvent{pid, index, MemoryKind::PageFault});
        if (fault->reason == TranslationStatus::PermissionDenied) {
            engine_.schedule(now, MemoryEvent{pid, index, MemoryKind::PermissionViolation});
        }
    }
    return result;
}

TranslationResult MemoryManager::read(ProcessId pid, VirtualAddress address) {
    return access(pid, address, AccessType::Read);
}

TranslationResult MemoryManager::write(ProcessId pid, VirtualAddress address) {
    return access(pid, address, AccessType::Write);
}

TranslationResult MemoryManager::execute(ProcessId pid, VirtualAddress address) {
    return access(pid, address, AccessType::Execute);
}

MemorySnapshot MemoryManager::snapshot() const {
    MemorySnapshot result{config_, ram_.snapshot(), {}, stats_};
    for (const auto& [pid, space] : spaces_) result.spaces.push_back(space.snapshot());
    return result;
}
} // namespace kernelx
