# Integration and regression evidence

Run `build-ci/engine/kernelx_tests --gtest_filter='System.*:ReplayIntegration.*:Debugger*.*:Snapshot.*'` after [building](../TESTING.md). The [five system tests](../engine/tests/system_tests.cpp) add independent expectations and full-image round trips.

| Scenario | Checks and outcome |
| --- | --- |
| A · Lifecycle | RR quantum 2, cost 1, two jobs of length 5 arriving at 0 and 1. The reader blocks after two CPU ticks for four ticks. At tick 4 it is blocked and the writer owns the CPU. Both eventually release their spaces and the ready queue drains. A separate FCFS job blocks twice with 4 CPU and 5 idle ticks, ending at 9. Passed. |
| B · Scheduling | Hand-worked table below. A separate late arrival during an already paid switch runs from 3 to 4, followed by the reserved job at 6. Both preemptive policies finish at 14. At an RR endpoint exec is rejected and the waiting job starts at 2. Passed. |
| C · Pressure | One frame, two tags, two PIDs using VPN 0. Write A255, read A0, read B255, read A1. First eviction removes A and writes back once. B alone is cached at tick 4. Three faults, one TLB hit, two evictions, zero final residents. Passed. |
| D · Scheduling plus memory | Timed access commands do not consume CPU time or block a job. A dirty eviction at an arrival is checked across six policies by PagingLifecycle. The integrated reader retains its four-tick I/O wait. Passed. |
| E · Restore and replay | Compare a native run with debugger state after each event. Restore and recapture each image. Replay from the first boundary at each distinct tick. Undo and redo at tick 4, fork, run, return to original and compare entire image and history. Passed. |
| F · Determinism | Existing replay tests span all six CPU policies and three replacement policies. Scheduler benchmarks compare complete results. The demo reproduced the final state, Gantt and history after replaying 95 events. Passed. |

## Independent hand calculation

Inputs in PID order are (arrival, CPU, priority) = (2,4,3), (3,2,1), (3,1,2). Smaller priority number wins. Quantum 2, switch cost 1, input order breaks simultaneous ties. Each character is a tick. A dot is idle and a dash is a switch. Each triple is P1/P2/P3.

| Policy | Expected and observed ticks | Completion | Waiting | Response |
| --- | --- | --- | --- | --- |
| FCFS | `..1111-22-3` | 6/9/11 | 0/4/7 | 0/4/7 |
| SJF | `..1111-3-22` | 6/11/8 | 0/6/4 | 0/6/4 |
| SRTF | `..1-3-22-111` | 12/8/5 | 6/3/1 | 0/3/1 |
| RR | `..11-22-3-11` | 12/7/9 | 6/2/5 | 0/2/5 |
| Priority | `..1111-22-3` | 6/9/11 | 0/4/7 | 0/4/7 |
| Preemptive priority | `..1-22-3-111` | 12/6/8 | 6/1/4 | 0/1/4 |

For example, SRTF runs P1 for one tick before P3 becomes eligible. P1 waits six ticks and resumes at 9. Its turnaround is 12 − 2 = 10. For each row the test checks contiguous positive intervals, seven CPU ticks, two idle ticks, switch count, elapsed accounting, turnaround = completion − arrival, utilization = 700 / elapsed percent and throughput = 3 / elapsed. Waiting measures ready time and excludes blocking. Response is first dispatch minus arrival. See [metric conventions](../SCHEDULING_METRICS.md).

## Snapshot coverage

[Capture](../engine/src/debugger/StateSerializer.cpp), [validation](../engine/src/debugger/SnapshotValidation.cpp) and [restore](../engine/src/debugger/StateRestorer.cpp) cover virtual time, lifecycle, heap, last sequence, history and outcomes, PID allocation, PCB transitions, parentage, wakes, ready order, CPU target/owner, deadline, expiration flag, slice accounting and decisions. Memory includes frame owners, spaces, PTEs, dirty bits, tagged translations and recency, policy state including Optimal cursor, counters, references and faults. Gantt segments derive from slices and events. Branch identity, edit points, checkpoint IDs and history origin are controller metadata checked separately. Custom callbacks are excluded. No timestamp-only comparison is accepted.

The kernel rejects a past timestamp before insertion. Same-time work gets a later sequence. Execution position counts completed events, independently of insertion order. Tick seeking drains recorded events through the selected tick. Tests also cover reset, cancellation, paused dispatch, simultaneous completions and unhandled or failing callbacks.
