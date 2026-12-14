#pragma once
#include "process/ContextSwitchManager.hpp"
#include "process/ReadyQueue.hpp"
#include "scheduler/Scheduler.hpp"
#include "memory/MemoryManager.hpp"
#include <functional>

namespace kernelx {
// The selector inspects ready PIDs and returns one of them without mutating state.
using ReadySelector = std::function<ProcessId(const ReadyQueue&, const ProcessTable&, Tick)>;

class ProcessManager {
public:
    explicit ProcessManager(Tick switch_cost = 0, ReadySelector selector = {}, MemoryConfig config = {});
    explicit ProcessManager(MemoryConfig config) : ProcessManager(0, {}, config) {}
    explicit ProcessManager(Scheduler scheduler, Tick switch_cost = 0, MemoryConfig config = {});
    ProcessId create(ProcessConfig config, std::optional<Tick> arrival = {});
    void terminate(ProcessId pid);
    void preempt(ProcessId pid);
    void block(ProcessId pid, Tick duration);

    ProcessId fork(ProcessId parent);
    void exec(ProcessId pid, ProcessConfig replacement);
    void wait(ProcessId parent, ProcessId child);
    void exit(ProcessId pid);

    // Control operations are synchronous between events. The kernel drives all elapsed time.
    void pause_at(Tick timestamp);
    std::optional<SimulationEvent> step() { return engine_.step(); }
    std::size_t run() { return engine_.run(); }
    std::size_t run_for(std::size_t limit) { return engine_.run_for(limit); }
    std::size_t resume() { return engine_.resume(); }
    void reset();

    [[nodiscard]] MemoryManager& memory() noexcept { return memory_; }
    [[nodiscard]] const MemoryManager& memory() const noexcept { return memory_; }
    [[nodiscard]] const auto& scheduler() const noexcept { return scheduler_; }
    [[nodiscard]] const SimulationEngine& kernel() const noexcept { return engine_; }
    [[nodiscard]] const ProcessTable& table() const noexcept { return table_; }
    [[nodiscard]] const ReadyQueue& ready() const noexcept { return ready_; }
    [[nodiscard]] const ContextSwitchManager& cpu() const noexcept { return cpu_; }
    [[nodiscard]] const ProcessControlBlock& get(ProcessId pid) const { return table_.at(pid); }

private:
    friend class StateCodec;
    void check_command() const;
    ProcessId insert(ProcessConfig config, Tick at, std::optional<ProcessId> parent);
    ProcessControlBlock& active(ProcessId pid);
    void observe(ProcessId pid);
    void charge_cpu();
    void emit(ProcessId pid, ProcessKind kind, std::optional<ProcessId> related = {},
              std::optional<MemoryKind> space_change = {});
    void make_ready(ProcessControlBlock& pcb, Cause cause);
    void try_dispatch();
    void request_decision();
    void schedule_cpu();
    void dispatch(ProcessId pid);
    void end_slice(ProcessId pid);
    void begin_io(ProcessControlBlock& pcb, Tick duration, bool at_endpoint);
    void finish_io(ProcessId pid);
    void notify_parent(const ProcessControlBlock& child);
    void finish(ProcessControlBlock& pcb, Cause cause, bool at_endpoint);

    ProcessTable table_;
    ReadyQueue ready_;
    ContextSwitchManager cpu_;
    ReadySelector selector_;
    std::optional<Scheduler> scheduler_;
    bool decision_pending_ = false;
    bool expired_ = false;
    SimulationEngine engine_;
    MemoryManager memory_;
};
} // namespace kernelx
