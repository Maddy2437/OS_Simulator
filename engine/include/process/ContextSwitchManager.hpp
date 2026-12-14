#pragma once
#include "core/SimulationEngine.hpp"
#include "process/ProcessTable.hpp"

namespace kernelx {
struct CpuSlice {
    ProcessId pid;
    Tick start;
    Tick end;
    Tick pc_start;
    Tick pc_end;
    bool operator==(const CpuSlice&) const = default;
};

[[nodiscard]] Tick checked_deadline(Tick now, Tick delay);

class ContextSwitchManager {
public:
    explicit ContextSwitchManager(Tick overhead);
    [[nodiscard]] std::optional<ProcessId> running() const noexcept { return running_; }
    [[nodiscard]] std::optional<ProcessId> target() const noexcept { return target_; }
    [[nodiscard]] Tick overhead() const noexcept { return overhead_; }
    [[nodiscard]] const auto& slices() const noexcept { return slices_; }
    [[nodiscard]] std::optional<Tick> slice_start() const noexcept {
        return running_ ? std::optional<Tick>{started_at_} : std::nullopt;
    }

private:
    friend class StateCodec;
    friend class ProcessManager;
    void select(SimulationEngine& engine, ProcessId pid);
    void finish_switch(SimulationEngine& engine, ProcessId reserved, ProcessId recipient);
    void cancel_switch(SimulationEngine& engine);
    void start(SimulationEngine& engine, const ProcessControlBlock& pcb);
    void replace_program(SimulationEngine& engine, ProcessControlBlock& pcb, ProcessConfig program);
    void account(ProcessControlBlock& pcb, Tick now);
    void stop(SimulationEngine& engine, const ProcessControlBlock& pcb, bool at_endpoint);
    Tick overhead_;
    std::optional<Tick> quantum_;
    std::optional<ProcessId> previous_;
    std::optional<ProcessId> target_;
    std::optional<ProcessId> running_;
    Tick released_at_ = 0;
    Tick accounted_at_ = 0;
    Tick started_at_ = 0;
    Tick pc_start_ = 0;
    Sequence pending_ = 0;
    std::vector<CpuSlice> slices_;
};
} // namespace kernelx
