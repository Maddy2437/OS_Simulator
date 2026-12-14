# Time-travel debugging

A debugger session runs the native process manager one kernel event at a
time. It preserves earlier states, checks replay against the recorded
dispatches and allows a workload edit on a separate branch. This milestone
provides C++ entry points and a demonstration. The dashboard is unchanged.

## Run the five experiments

```bash
cmake -S . -B build-Release -DCMAKE_BUILD_TYPE=Release
cmake --build build-Release --parallel 4
./build-Release/engine/kernelx_debugger_demo
ctest --test-dir build-Release -R '^(Snapshot|Debugger|ReplayIntegration)' --output-on-failure
```

The [demo](engine/src/debugger_demo.cpp) runs Round Robin with quantum 2,
one tick of switch overhead, two frames, a two-line TLB and FIFO replacement.
P1 needs seven CPU ticks and waits for I/O after two. P2 needs six CPU
ticks. There are six scheduled accesses. P1 and P2 both use VA 42.

| Experiment | Observed result |
| --- | --- |
| A · Restore | Position 42, tick 3. P1 is blocked. There are five pending events, two occupied frames, two faults and one TLB hit. |
| B · Undo | Event 43 at tick 4 evicts a dirty page. Faults rise to three, write-backs to one and pending work to 16. Stepping back restores the complete position 42 image, including its dirty mapping. |
| C · Replay | From position 22 at tick 1, replaying 95 events reproduces the exact state, event metadata and Gantt chart at position 117, tick 17. There are four faults, two TLB hits, four misses, two evictions, one write-back and no occupied frames. |
| D · Compare | Between ticks 1 and 4, P1 goes from Running to Blocked, P2 from Ready to Running. The comparison reports one additional switch, two frame changes, three changed page entries and two additional faults. |
| E · Branch | A three-tick job added at position 42 gives branch 2 three processes, 134 events and completion at tick 23. Branch 1 remains intact at tick 17. |

## Use the C++ API

This example can be compiled against the native engine. The source
ProcessManager remains independent. Configure it before any events execute.

```cpp
#include "debugger/DebuggerController.hpp"
#include <cassert>

int main() {
    using namespace kernelx;
    MemoryConfig config;
    config.replacement = ReplacementAlgorithm::Lru;
    config.tlb_capacity = 4;
    ProcessManager seed{Scheduler{SchedulingAlgorithm::RoundRobin, 2}, 1, config};
    auto pid = seed.create({"A", 7, 1, 0, IoPlan{2, 3}});
    seed.create({"B", 5});
    seed.memory().reserve_page(pid, VirtualPage{1});
    seed.memory().schedule_access(1, pid, VirtualAddress{298}, AccessType::Write);

    DebuggerController d{seed, "example", 50};
    auto original = d.active_branch();
    d.run_until_time(1);
    auto early = d.checkpoint();
    d.run();
    auto end = d.checkpoint();
    auto final_state = StateCodec::capture(d.simulation());

    d.restore(early);
    bool advanced = d.step_forward();
    bool reversed = d.step_backward();
    assert(advanced && reversed);
    assert(StateCodec::capture(d.simulation()) == d.snapshots().get(early).state);
    d.run();
    assert(StateCodec::capture(d.simulation()) == final_state);
    auto difference = d.compare(early, end);
    assert(difference.terminated.size() == 2);

    d.restore(early);
    d.branch("extra job", AddJob{{"C", 3}});
    d.run();
    assert(d.simulation().table().size() == 3);
    d.select_branch(original);
    assert(StateCodec::capture(d.simulation()) == final_state);
}
```

## Navigate

[DebuggerController](engine/include/debugger/DebuggerController.hpp)
exposes a read-only live simulation. Treat references into that simulation
as short lived. Restore, seek, branch or rollback may replace the owner.
Copy a snapshot or use the session's immutable snapshot store for long-lived
inspection.

| Call | Boundary semantics |
| --- | --- |
| `position()` | Number of executed events. Zero is the configured initial state, before all tick-zero events. |
| `step_forward()` | Execute one dispatch. Before the recorded tip, check it against the original row. At the tip, extend the history. Returns false with no pending work. |
| `step_backward()` | Restore and replay to the preceding position. Returns false at zero. |
| `seek(EventPosition{n})` | Reconstruct recorded position n, with the first n events applied. |
| `seek_sequence(id)` | Stop after the recorded event with this heap insertion ID. Cancelled and unexecuted IDs are absent. |
| `seek_time(t)` | Last recorded boundary at or before t, including all recorded events at t. Later times select the recorded tip. |
| `beginning()`, `latest()` | Navigate to the root or recorded tip of the active branch. |
| `run_until(position)` | Execute forward to a position, extending the recording as necessary. An unreachable position throws after completion. |
| `run_until_time(t)` | Execute all pending events through t, including same-tick follow-ups. The clock stays at the last executed tick. |
| `run()` | Continue until no work remains. Time-based runs and full runs default to a one-million-event budget. |
| `checkpoint()`, `restore(id)` | Save the current boundary or switch to the snapshot's owning branch and restore that boundary. |
| `branch(name, edit)`, `select_branch(id)` | Apply a typed edit on a new branch or return to a saved branch's tip. |

Queries for missing IDs, invalid positions and negative timestamps throw.
Forward runs reject earlier targets. Budget exhaustion leaves the last
completed boundary inspectable. The debugger steps across timer pauses.
Use the ordinary process manager when a timer should end a run.

## Inspect history and compare

- `timeline()` returns the active branch, cursor, time and insertion ID at
  each position, checkpoint metadata, edit positions and any known completion.
  The initial point uses sequence zero. A completed branch retains its
  completion marker while the user inspects earlier positions.
- `history().at(position)` reads an executed event with its outcome, origin
  branch, subject, optional memory detail, process transitions, decisions and
  completed CPU slices. `history(branch_id)` also works for an inactive branch.
- `history().filter(EventFilter::Memory, pid)` selects a process's memory
  events, including either side of a replacement. The PID is optional.
  Other filters are All, Scheduling and Transitions.
- `compare(a, b)` returns a [StateDiff](engine/include/debugger/StateDiff.hpp)
  in the requested direction. Keyed edits contain optional before and after
  values. A missing before value means addition and a missing after value
  means removal. Page entries expose rights, accessed and dirty bits. TLB
  changes include recency. Counter pairs preserve the original unsigned
  values even for backward comparisons.
- CPU segments, decisions and fault histories retain a common-prefix length
  and the removed and added tails. The chart builder is shared with the
  scheduler. Comparisons do not move the live cursor. Inspect full PCB
  transitions via `processes.at(pid).after->transitions.values()` when
  the after value exists.

See [snapshot design](SNAPSHOT_DESIGN.md), [replay and branches](REPLAY_MODEL.md),
[measurements](BENCHMARKS.md) and [testing](TESTING.md).
