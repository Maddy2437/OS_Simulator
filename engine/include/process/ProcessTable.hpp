#pragma once
#include "core/SimulationClock.hpp"
#include "process/ProcessId.hpp"
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace kernelx {
enum class ProcessState { New, Ready, Running, Blocked, Terminated };
enum class Cause { Admit, Dispatch, Preempt, RequestIo, IoDone, Wait, ChildExit, Exit, Kill, Reject };
[[nodiscard]] std::string_view to_string(ProcessState state) noexcept;
[[nodiscard]] ProcessState next_state(ProcessState current, Cause cause);

struct Transition {
    Tick at;
    ProcessState from;
    ProcessState to;
    Cause cause;
    bool operator==(const Transition&) const = default;
};

struct IoPlan {
    Tick after_cpu;
    Tick duration;
    bool operator==(const IoPlan&) const = default;
};

struct ProcessConfig {
    std::string name;
    Tick burst;
    int priority = 0;
    std::uint64_t memory_bytes = 0;
    std::optional<IoPlan> io{};
    void validate() const;
    bool operator==(const ProcessConfig&) const = default;
};

struct ProcessControlBlock {
    ProcessControlBlock(ProcessId id, std::optional<ProcessId> parent_id, ProcessConfig config, Tick at);
    ProcessControlBlock(const ProcessControlBlock&) = delete;
    ProcessControlBlock& operator=(const ProcessControlBlock&) = delete;

    const ProcessId pid;
    const std::optional<ProcessId> parent;
    ProcessConfig program;
    ProcessState state = ProcessState::New;
    const Tick arrival;
    Tick pc = 0;
    Tick remaining;
    Tick cpu_time = 0;
    Tick waiting_time = 0;
    std::optional<Tick> ready_since;
    std::optional<Tick> first_dispatch;
    std::optional<Tick> last_dispatch;
    std::optional<Tick> completion;
    std::optional<Tick> io_due;
    bool planned_io_issued = false;
    std::optional<std::uint64_t> pending_wakeup; // Arrival or I/O sequence, only while pending.
    std::optional<ProcessId> waiting_for;
    std::vector<Transition> transitions;
    std::vector<std::size_t> event_indices;
    [[nodiscard]] Tick current_burst() const noexcept {
        if (program.io && !planned_io_issued) return program.io->after_cpu - pc;
        return remaining;
    }
    [[nodiscard]] std::optional<Tick> turnaround() const noexcept;
    [[nodiscard]] Tick waiting_at(Tick now) const;
    bool operator==(const ProcessControlBlock&) const = default;
};

class ProcessTable {
public:
    [[nodiscard]] const ProcessControlBlock& at(ProcessId pid) const { return rows_.at(pid); }
    void validate_io_completion(ProcessId pid, Tick at) const;
    [[nodiscard]] const auto& entries() const noexcept { return rows_; }
    [[nodiscard]] std::size_t size() const noexcept { return rows_.size(); }

private:
    friend class StateCodec;
    friend class ProcessManager;
    ProcessControlBlock& insert(ProcessConfig config, Tick at, std::optional<ProcessId> parent);
    ProcessControlBlock& edit(ProcessId pid) { return rows_.at(pid); }
    void transition(ProcessControlBlock& pcb, Cause cause, Tick now);
    std::map<ProcessId, ProcessControlBlock> rows_;
    std::int64_t next_pid_ = 1;
};
} // namespace kernelx
