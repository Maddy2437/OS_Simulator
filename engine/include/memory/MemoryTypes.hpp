#pragma once
#include "core/SimulationClock.hpp"
#include "process/ProcessId.hpp"
#include <cstddef>
#include <optional>
#include <string_view>

namespace kernelx {
enum class VirtualAddress : std::uint64_t {};
enum class PhysicalAddress : std::uint64_t {};
enum class VirtualPage : std::uint64_t {};
enum class FrameId : std::uint64_t {};

enum class ReplacementAlgorithm { Manual, FreeOnly, Fifo, Lru, Optimal };
enum class ReplacementScope { Global, Local };
[[nodiscard]] std::string_view to_string(ReplacementAlgorithm algorithm);

struct MemoryConfig {
    unsigned virtual_bits = 16;
    unsigned physical_bits = 16;
    std::uint64_t page_size = 256;
    std::uint64_t physical_bytes = 16 * 1024;
    std::uint64_t max_virtual_bytes = 64 * 1024;
    std::size_t tlb_capacity = 0;
    ReplacementAlgorithm replacement = ReplacementAlgorithm::Manual;
    ReplacementScope scope = ReplacementScope::Global;
    [[nodiscard]] bool demand() const noexcept { return replacement != ReplacementAlgorithm::Manual; }
    void validate() const;
    [[nodiscard]] std::uint64_t frame_count() const;
    [[nodiscard]] std::uint64_t limit_for(std::uint64_t requested) const;
    bool operator==(const MemoryConfig&) const = default;
};

struct Permissions {
    bool read = true;
    bool write = true;
    bool execute = false;
    bool operator==(const Permissions&) const = default;
};

enum class FaultResolution { None, Loaded, Replaced, Exhausted, NoEligibleVictim };
enum class AccessType { Read, Write, Execute };
enum class TranslationStatus { Success, InvalidSpace, InvalidAddress, Unmapped, NotPresent, PermissionDenied };
[[nodiscard]] std::string_view to_string(TranslationStatus status);

struct PageFault {
    ProcessId pid;
    VirtualAddress address;
    VirtualPage vpn;
    AccessType access;
    TranslationStatus reason;
    Tick at;
    bool operator==(const PageFault&) const = default;
};

struct TranslationResult {
    ProcessId pid;
    VirtualAddress address;
    VirtualPage vpn;
    std::uint64_t offset;
    AccessType access;
    Tick at;
    TranslationStatus status;
    std::optional<FrameId> frame{};
    std::optional<PhysicalAddress> physical{};
    FaultResolution resolution = FaultResolution::None;
    [[nodiscard]] std::optional<PageFault> fault() const;
    bool operator==(const TranslationResult&) const = default;
};
} // namespace kernelx
