#pragma once
#include "debugger/FrozenLog.hpp"
#include "process/ProcessManager.hpp"

namespace kernelx {
inline constexpr unsigned snapshot_schema = 1;

struct KernelImage {
    SimulationState state{};
    bool pause_requested{};
    Sequence last_issued{};
    std::vector<SimulationEvent> heap;
    FrozenLog<SimulationEvent> events;
    FrozenLog<EventOutcome> outcomes;
    bool operator==(const KernelImage&) const = default;
};

struct ProcessImage {
    ProcessId pid;
    std::optional<ProcessId> parent;
    ProcessConfig program;
    ProcessState state;
    Tick arrival, pc, remaining, cpu_time, waiting_time;
    std::optional<Tick> ready_since, first_dispatch, last_dispatch, completion, io_due;
    bool planned_io_issued;
    std::optional<Sequence> pending_wakeup;
    std::optional<ProcessId> waiting_for;
    FrozenLog<Transition> transitions;
    FrozenLog<std::size_t> event_indices;
    bool operator==(const ProcessImage&) const = default;
};

struct CpuImage {
    Tick overhead{};
    std::optional<Tick> quantum;
    std::optional<ProcessId> previous, target, running;
    Tick released_at{}, accounted_at{}, started_at{}, pc_start{};
    Sequence pending{};
    std::optional<SchedulingAlgorithm> algorithm;
    bool decision_pending{}, expired{};
    FrozenLog<CpuSlice> slices;
    FrozenLog<Decision> decisions;
    bool operator==(const CpuImage&) const = default;
};

struct MemoryImage {
    MemorySnapshot view;
    std::uint64_t tlb_sequence{};
    ReplacementState replacement;
    FrozenLog<MemoryDetail> details;
    FrozenLog<ReferenceRecord> references;
    FrozenLog<PageFault> faults;
    bool operator==(const MemoryImage&) const = default;
};

struct SimulationSnapshot {
    unsigned schema = snapshot_schema;
    KernelImage kernel;
    std::int64_t next_pid{};
    std::map<ProcessId, ProcessImage> processes;
    std::deque<ProcessId> ready;
    CpuImage cpu;
    MemoryImage memory;
    [[nodiscard]] std::size_t new_bytes() const;
    bool operator==(const SimulationSnapshot&) const = default;
};

// Only supports the native ProcessManager dispatcher and deterministic built-in policies.
class StateCodec {
public:
    [[nodiscard]] static SimulationSnapshot capture(const ProcessManager& os);
    static void validate(const SimulationSnapshot& saved);
    [[nodiscard]] static std::unique_ptr<ProcessManager> restore(const SimulationSnapshot& saved);

private:
    friend class SnapshotManager;
    static SimulationSnapshot encode(const ProcessManager& os, const SimulationSnapshot* previous);
    static void restore_memory(MemoryManager& memory, const MemoryImage& saved);
};
} // namespace kernelx
