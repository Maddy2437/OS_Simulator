# CPU scheduling

One CPU runs on the kernel's signed 64-bit virtual clock. All intervals are
half-open. Processes enter Ready on admission at their arrival tick or on
wakeup. A positive program burst is total CPU demand. An optional I/O plan
splits it into two CPU bursts. The current burst ends at the next planned
block or exit. Execution alone advances the program counter.

| Policy | Choice from Ready | When an owner can lose the CPU |
| --- | --- | --- |
| FCFS | Front of the queue | Block or exit |
| SJF | Shortest next CPU burst | Block or exit |
| SRTF | Fewest ticks left in the current burst | Also when a strictly shorter burst becomes ready |
| RR | Front of the queue | Also on expiry of the positive quantum |
| Priority | Smallest signed priority number | Block or exit |
| Preemptive priority | Smallest signed priority number | Also when a strictly smaller number becomes ready |

Equal ranks use ready insertion order. The queue has a unique position for
each PID. Simultaneous initial arrivals use input order, hence ascending PID.
A returning process joins the tail. Equal rank never displaces a running owner.
Static priority and shortest-burst policies can starve work under an unbounded
stream of better arrivals. No aging adjustment is applied.

## Events and handoffs

For a preloaded workload the first trigger queues one same-tick scheduling
point behind existing events. Arrivals and I/O completions join Ready in
kernel sequence order. Natural completion or blocking wins over expiry.
At expiry the old owner rejoins **after** same-tick arrivals and wakeups.
The CPU books a single deadline, so preemption cancels the obsolete endpoint.
The simulation ends on the last exit after all same-tick notices drain.

The first dispatch, resumption after an idle gap and consecutive slices of
one PID are free. An immediate change of PID consumes the configured
nonnegative switch cost, even if it exceeds either CPU burst. Count each
such handoff once, including at cost zero. ContextSwitchStarted identifies
the initial reservation. It stays Ready during the switch. At
ContextSwitchCompleted, SRTF and preemptive priority can redirect to a
strictly better candidate without another charge. CpuDispatch identifies
the actual recipient. An admission or wakeup between completion and dispatch
rechecks these two preemptive policies and can replace the pending dispatch
at the same tick without another handoff. Other policies honor the original
reservation. While paused at a due RR deadline, process the timer and scheduling
point before issuing running-owner commands such as exec.

## Run a workload

Build the [native targets](TESTING.md) first. From the repository root, run

```bash
exe=./build-Release/engine/kernelx_schedule
"$exe" --scenario D --algorithm srtf
"$exe" --scenario E --algorithm rr --quantum 2 --switch 1
"$exe" --scenario A --compare
"$exe" --algorithm priority-preemptive --switch 2 \
  --process 0,6,1,2,3 --process 1,4,3 --process 3,5,2
```

Use one of `fcfs`, `sjf`, `srtf`, `rr`, `priority` or `priority-preemptive`.
The default is FCFS on A with quantum 2 and zero overhead. Set a positive
quantum even when comparing all policies. Only RR uses it. The command
accepts either a scenario or repeated process descriptions. The first
three integers are arrival, total CPU demand and signed priority. Two
optional integers specify the cumulative CPU offset of an I/O request
and its duration. The offset must be strictly inside the burst and the
duration must be positive. Invalid input or an incomplete run exits nonzero.

| Scenario | Processes in PID order, given as (arrival, demand, priority) | Focus |
| --- | --- | --- |
| A | (0,5,3), (1,3,1), (2,8,2), (3,2,4) | Mixed ranks |
| B | (3,4,2), (10,2,1) | Initial and internal idle gaps |
| C | (0,5,3), (0,2,1), (0,4,2) | Same-tick admissions |
| D | (0,10,3), (2,2,1), (4,1,2) | Interruption and arrival at completion |
| E | (0,7,2), (1,5,1), (2,3,3) | Arrival on a quantum boundary |
| F | (0,6,1), (1,4,3), (3,5,2) | P1 blocks for three ticks after two CPU ticks |

### Reading a decision

In scenario D, SRTF runs P1 over [0,2). At tick 2, P2 needs two ticks
and P1 still needs eight. P2 interrupts P1. At tick 4, P2 exits as P3
arrives. P3 needs one tick, so P1 waits until tick 5 and finishes at 13.
The cancelled P1 deadline at tick 10 never appears as an executed event.

| Tick | Action | PID | Criterion | Value | Other PID | Other value |
| ---: | --- | --- | --- | ---: | --- | ---: |
| 0 | Select | P1 | RemainingBurst | 10 | — | — |
| 2 | Preempt | P2 | RemainingBurst | 2 | P1 | 8 |
| 4 | Select | P3 | RemainingBurst | 1 | — | — |
| 5 | Select | P1 | RemainingBurst | 8 | — | — |

Each [Decision](engine/include/scheduler/Scheduler.hpp) includes the policy
and tick. Select identifies a reservation. Preempt identifies the incoming
owner and displaced process. Continue keeps the owner against a challenger.
Redirect replaces a reservation. Requeue carries the expired PID and quantum.
FIFO uses rank zero for the front. A tie flag records equal winning ranks or
equality with the owner on Continue. The CLI formats these fields through
`explain`. The chart uses actual execution, including the final dispatch
after any redirect. If a blocked source wakes during a paid switch and wins
again, the elapsed overhead and the original handoff still count.

## Native integration

```cpp
#include "scheduler/Simulation.hpp"

const auto jobs = kernelx::scenario('E');
const kernelx::ScheduleConfig config{.quantum = 2, .switch_cost = 1};
const auto rr = kernelx::simulate(jobs, kernelx::SchedulingAlgorithm::RoundRobin, config);
const auto all = kernelx::compare(jobs, config);
```

Each call to `simulate` creates a manager and scheduler with fresh IDs,
events, policy and counters. It consumes a const workload. A result owns
its algorithm, [metrics](SCHEDULING_METRICS.md), Gantt data, decisions and
event history. For interactive use construct
`ProcessManager os{Scheduler{SchedulingAlgorithm::Srtf}, 1}` in the
`kernelx` namespace and use the [manager controls](PROCESS_MANAGEMENT.md).
The legacy selector remains available for existing clients.

### Cost and bounds

With R ready and N total processes, FIFO choice is O(1). Ranked policies
scan ready IDs and use map lookup for O(R log N) time. Membership checks
and removal in the existing queue are O(R). Kernel insertions and pops
cost O(log E) for E pending events. Cancelling a preempted endpoint is
O(E). The chart merges ordered records and CPU slices in linear time.
A single long CPU burst can finish with one endpoint. RR retains one
slice per quantum even without competition, so a tiny quantum can produce
a large history. The convenience API defaults to 1,000,000 delivered events
per policy. It throws `std::length_error` on exhaustion with pending work.
Callers can set `ScheduleConfig::event_limit` or step a manager directly.
All six comparison results retain their own histories in memory.
