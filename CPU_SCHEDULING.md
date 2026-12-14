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
the actual recipient. Other policies honor the original reservation.
