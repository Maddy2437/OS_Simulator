#pragma once
#include "events/MemoryEvents.hpp"
#include "memory/AddressTranslator.hpp"
#include "memory/MemoryStatistics.hpp"
#include "memory/MemoryPerformance.hpp"
#include <variant>

namespace kernelx {
class SimulationEngine;
class ProcessManager;

enum class AllocationStatus { Mapped, Exhausted };
struct AllocationResult {
    AllocationStatus status;
    std::optional<FrameId> frame;
    bool operator==(const AllocationResult&) const = default;
};

struct PageChange {
    VirtualPage vpn;
    PageTableEntry entry;
    bool operator==(const PageChange&) const = default;
};
struct SpaceChange {
    std::uint64_t bytes;
    bool operator==(const SpaceChange&) const = default;
};
struct AccessRequest {
    VirtualAddress address;
    AccessType type;
    bool operator==(const AccessRequest&) const = default;
};
using MemoryDetail = std::variant<AccessRequest, PageChange, TranslationResult, SpaceChange, TlbEntry,
                                  PageReference, ReplacementInfo>;

struct MemorySnapshot {
    MemoryConfig config;
    PhysicalSnapshot physical;
    std::vector<SpaceSnapshot> spaces;
    MemoryStatistics statistics;
    MemoryPerformance performance;
    std::vector<TlbEntry> translations;
    bool operator==(const MemorySnapshot&) const = default;
};

class MemoryManager {
public:
    MemoryManager(const MemoryManager&) = delete;
    MemoryManager& operator=(const MemoryManager&) = delete;

    // Reserve without residency, map an existing reservation, or do both atomically.
    void reserve_page(ProcessId pid, VirtualPage vpn, Permissions permissions = {});
    [[nodiscard]] AllocationResult map_page(ProcessId pid, VirtualPage vpn,
                                            std::optional<FrameId> requested = {});
    [[nodiscard]] AllocationResult allocate_page(ProcessId pid, VirtualPage vpn,
        Permissions permissions = {}, std::optional<FrameId> requested = {});
    void unmap_page(ProcessId pid, VirtualPage vpn);
    void free_page(ProcessId pid, VirtualPage vpn);
    void protect(ProcessId pid, VirtualPage vpn, Permissions permissions);

    [[nodiscard]] TranslationResult read(ProcessId pid, VirtualAddress address);
    [[nodiscard]] TranslationResult write(ProcessId pid, VirtualAddress address);
    [[nodiscard]] TranslationResult execute(ProcessId pid, VirtualAddress address);

    // A command on the existing kernel heap. Unlike MemoryAccess, this performs the operation.
    void schedule_access(Tick at, ProcessId pid, VirtualAddress address, AccessType type);
    void flush_tlb();
    void invalidate_tlb(ProcessId pid);
    void invalidate_tlb(ProcessId pid, VirtualPage vpn);
    void prepare_trace(const ReferenceTrace& trace);
    void finish_trace() const;
    [[nodiscard]] MemoryPerformance performance() const;
    [[nodiscard]] const auto& frame_owners() const noexcept { return ram_.frames_.owners(); }
    [[nodiscard]] const auto& references() const noexcept { return references_; }
    [[nodiscard]] const Tlb& tlb() const noexcept { return tlb_; }
    [[nodiscard]] const MemoryConfig& config() const noexcept { return config_; }
    [[nodiscard]] bool has_space(ProcessId pid) const { return spaces_.contains(pid); }
    [[nodiscard]] const VirtualAddressSpace& space(ProcessId pid) const { return spaces_.at(pid); }
    [[nodiscard]] const auto& faults() const noexcept { return faults_; }
    [[nodiscard]] const auto& statistics() const noexcept { return stats_; }
    [[nodiscard]] const auto& details() const noexcept { return details_; }
    [[nodiscard]] const MemoryDetail& detail(const MemoryEvent& event) const { return details_.at(event.detail); }
    [[nodiscard]] MemorySnapshot snapshot() const;

private:
    friend class StateCodec;
    friend class ProcessManager;
    MemoryManager(SimulationEngine& engine, MemoryConfig config);
    MemoryKind create_space(ProcessId pid, std::uint64_t bytes);
    MemoryKind destroy_space(ProcessId pid);
    void replace_space(ProcessId pid, std::uint64_t bytes);
    void reset();
    void check() const;
    [[nodiscard]] bool tracing() const { return config_.demand() || config_.tlb_capacity; }
    [[nodiscard]] FaultResolution handle_fault(ReferenceRecord& reference);
    void cache_translation(const TranslationResult& result, PageTableEntry& entry);
    void report_fault(const TranslationResult& result, std::uint32_t index);
    std::uint32_t publish(ProcessId pid, MemoryKind kind, MemoryDetail detail);
    AllocationResult bind(ProcessId pid, VirtualPage vpn, std::optional<FrameId> requested,
                          std::optional<Permissions> fresh);
    TranslationResult access(ProcessId pid, VirtualAddress address, AccessType type);

    SimulationEngine& engine_;
    MemoryConfig config_;
    PhysicalMemory ram_;
    AddressSpaces spaces_;
    Tlb tlb_;
    PageReplacementManager replacement_;
    MemoryStatistics stats_;
    MemoryPerformance performance_;
    std::vector<ReferenceRecord> references_;
    std::vector<PageFault> faults_;
    std::vector<MemoryDetail> details_;
};
} // namespace kernelx
