# Process management

KERNELX models one CPU, integer virtual time and process metadata. No system
call in this module launches a host process. The default selector takes the
first ready PID. For same-tick policy selection and comparisons see
[CPU scheduling](CPU_SCHEDULING.md).

## Try the scenario

From the repository root, with a C++20 compiler and CMake 3.24+ installed, run

```bash
cmake -S . -B build-Release -DCMAKE_BUILD_TYPE=Release
cmake --build build-Release --parallel 4
./build-Release/engine/kernelx_process_demo
ctest --test-dir build-Release --output-on-failure
```

The [demo](engine/src/process_demo.cpp) creates three workloads. P1 requests I/O
after consuming two CPU ticks. It waits for three ticks, becomes ready at tick 5
and resumes at tick 14. It still needs four CPU ticks at that point.

| Interval | CPU activity | Explanation |
| --- | --- | --- |
| [0, 2) | P1 | P2 arrives at tick 1. P1 blocks at 2. |
| [2, 3) | Switch | P2 is reserved. P3 arrives at 3. |
| [3, 7) | P2 | P1 rejoins the tail behind P3 at 5. |
| [7, 8) | Switch | P3 is next in the ready queue. |
| [8, 13) | P3 | P3 consumes its full five ticks. |
| [13, 14) | Switch | Restore P1 at program counter 2. |
| [14, 18) | P1 | P1 reaches program counter 6 and exits. |

The trace contains 15 CPU ticks and three switch ticks. I/O overlaps CPU work.

| Process | Arrival | CPU time | Ready wait | Completion | Turnaround |
| --- | ---: | ---: | ---: | ---: | ---: |
| P1 | 0 | 6 | 9 | 18 | 18 |
| P2 | 1 | 4 | 2 | 7 | 6 |
| P3 | 3 | 5 | 5 | 13 | 10 |

The executable prints these values directly from PCBs, CPU slices and the kernel
log. [Integration tests](engine/tests/process_manager_tests.cpp) independently
assert intervals and totals.

## Ownership and PCB fields

`ProcessManager` owns one Day 2 engine, a process table, a ready queue and
a context-switch manager. Each manager is an isolated simulation. The public
inspection API returns const references. `get(pid)` throws `std::out_of_range`
for an unknown PID. Do not keep references across `reset()`.

The table owns noncopyable PCBs in a map keyed by scoped `ProcessId`. It assigns
positive IDs monotonically, independent of process name and arrival order. Equal
names are allowed. Completed rows remain inspectable until reset. Only the
manager can edit a live row. The Day 2 arrival and I/O messages retain their
integer fields for compatibility. Conversion occurs at the event boundary.

| Field | Meaning |
| --- | --- |
| `pid`, `parent` | Immutable identity and optional original parent. Parent links remain historical after death. |
| `program` | Image name, positive CPU burst, priority, requested memory bytes and an optional I/O plan. A zero request selects the configured maximum. A positive request sets the exact virtual limit. |
| `state`, `transitions` | Current state and timestamped changes with old state, new state and cause. |
| `pc`, `remaining` | Work consumed and left in this image. One CPU tick advances the simulated program counter by one. |
| `cpu_time` | Lifetime CPU use for this PID. Inherited progress does not count as child usage. |
| `arrival`, `first_dispatch`, `last_dispatch`, `completion` | Absolute ticks. A missing timestamp denotes a milestone not yet reached. |
| `waiting_time`, `ready_since` | Closed Ready intervals plus an optional open interval. Use `waiting_at(now)` to include the open one. Switch delay counts as ready waiting. |
| `turnaround()` | Completion minus arrival. Empty before completion or for rejection before arrival. |
| `io_due`, `pending_wakeup`, `planned_io_issued` | I/O deadline, cancellable arrival or I/O sequence and whether the image's planned request has fired. |
| `waiting_for` | Direct child whose exit will wake this parent. Mutually exclusive with an I/O deadline. |
| `event_indices` | Zero-based references into the engine log for delivered events addressed to this PID. |

## State changes

`next_state` checks the following table. `ProcessTable::transition` updates
timestamps and ready waiting and appends a transition. Unlisted combinations
throw. A rejected command does not become a simulated state transition.

| From | Cause | To |
| --- | --- | --- |
| New | Admit on arrival | Ready |
| New | Reject before admission | Terminated |
| Ready | Dispatch after switch completion | Running |
| Ready | Administrative kill | Terminated |
| Running | Explicit preemption | Ready |
| Running | I/O request or child wait | Blocked |
| Running | Burst completion, exit or kill | Terminated |
| Blocked | Matching I/O completion or selected child exit | Ready |
| Blocked | Administrative kill | Terminated |

Creation validates a nonblank name, positive burst, arrival at or after the
current tick and a valid optional I/O plan. It allocates a New PCB immediately,
schedules ProcessCreated at the current tick and ProcessArrival at the requested
tick. Admission occurs when the arrival is processed, even for a same-tick
creation. This makes New observable. Each PCB receives a private empty address space
at creation. Its virtual limit is checked before a PID is allocated.
[Memory management](MEMORY_MANAGEMENT.md) describes mapping, inspection and
fault handling. `terminate(pid)` rejects a New process or
kills an admitted one. It removes queue membership, releases CPU ownership and
cancels any pending arrival, I/O, execution deadline or reservation as appropriate.
Repeated termination throws. A Terminated process never becomes runnable again.
All exit paths release its frames and remove its address space. The completed
PCB and kernel event history remain available until reset.

## Selection, switches and accounting

`ReadyQueue` stores unique PIDs in a deque. Removing the front is O(1).
Membership checks, duplicate protection and removal by PID are O(n).
Process table lookup is O(log n). The optional `ReadySelector` callback receives
a const ready queue, a const table and the current tick. It must be a deterministic,
read-only function returning a ready PID. The manager validates its choice.
The separate Scheduler constructor opts into the six policies, coalesced
decisions and optional quantum expiry. Selection runs inside the kernel so
an exception stops the run in Failed. Reset is then required.

A selected PID remains Ready and reserved until CpuDispatch. Occupancy and
reservation are mutually exclusive. The legacy selector keeps its reservation.
SRTF and preemptive priority recheck the target at switch completion.
ContextSwitchStarted records the target and optional outgoing PID.
ContextSwitchCompleted is scheduled through the same heap. It schedules
CpuDispatch, which removes the PID from Ready, restores the PCB, starts its next
slice and emits ProcessDispatched. Zero-cost transitions still generate events.

An immediate handoff to a different PID costs the configured nonnegative number
of ticks. First dispatch, dispatch after an idle gap and immediate continuation
of the same PID cost zero. Terminating a reserved target cancels its pending
completion or dispatch and emits ContextSwitchCancelled. Elapsed delay stays
in the clock. If a tick has elapsed since CPU release, the replacement starts
from idle. No process receives CPU credit during switching.

The CPU books one endpoint at the next planned I/O point, image completion
or earlier Round Robin quantum expiry.
At every delivered event it charges the running PCB only for elapsed ticks since
the previous update. On release it saves a half-open slice with start, end and
both program counters. An immediate external command can produce a zero-length
slice. Preemption returns the PID to the queue tail and cancels the old endpoint.
The simulation never sleeps. Checked deadlines reject signed time overflow.

## I/O and simulated calls

- `block(pid, duration)` requires the running owner and a positive duration.
  An optional image plan triggers once at a strictly interior CPU offset.
  The request posts IoRequest and ProcessBlocked, saves the context and books
  IoCompleted. Only a matching blocked PID and deadline can wake the process.
  Unknown, early and duplicate completions are errors. No external wakeup
  injection API is exposed.
- `fork(parent)` requires the running process. The child inherits the current
  image, counter, remaining work, priority and planned I/O progress. It receives
  a new PID, fresh accounting and its own arrival at the current tick. The
  parent keeps running. The child gets the same virtual byte limit and an
  empty page table. No pages, open files or host resources are copied.
- `exec(pid, config)` validates the replacement, closes the old CPU slice and
  starts the new image on the same CPU without a switch. It resets the program
  counter, remaining burst and planned I/O progress. PID, parent, arrival,
  previous history and lifetime CPU time survive. A valid replacement releases
  the prior mappings and starts a fresh address space. A rejected replacement
  leaves both the old image and the old address space intact.
- `wait(parent, child)` requires a running caller and a direct child. An already
  terminated child returns immediately. Otherwise the parent blocks until that
  particular child exits or is killed. Unrelated child exits cannot wake it.
- `exit(pid)` ends the running process early. Natural burst completion follows
  the same exit path. A matching waiting parent becomes Ready. Children of a
  terminated parent continue independently and keep the historical parent ID.

These operations omit Unix return registers, address spaces, copy-on-write,
signals, exit codes, reaping, zombies and reparenting. Waiting on the same
finished child again returns immediately. There is no device contention.

## Stepping and inspection

```cpp
kernelx::ProcessManager os(1);
auto parent = os.create({"parent", 8});
os.pause_at(2);
os.run();
auto child = os.fork(parent);
os.wait(parent, child);
os.resume();
const auto& finished = os.get(parent);
```

Manager commands run synchronously between events. Notifications are delivered
by the next kernel steps at the same virtual time. The transition history
records state changes immediately. For example, a blocked PCB can be visible
before the ProcessBlocked notice reaches its log index. `pause_at` schedules a
timer with normal insertion ordering. If an earlier-inserted timer shares a
tick with a due CPU endpoint, consume the endpoint before issuing a competing
running-process command. Administrative termination can still cancel the endpoint.
Use `reset()` on the manager to clear the table, CPU, event history, IDs and
queue together. Reset also clears all addresses, frame ownership, faults
and counters. It retains memory configuration, the selector or policy,
quantum and switch cost.
Scheduler decisions and pending decision flags clear on reset.
