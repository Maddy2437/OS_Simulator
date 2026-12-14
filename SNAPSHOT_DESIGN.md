# Snapshot design

## Boundary and ownership

[SimulationSnapshot](engine/include/debugger/SimulationSnapshot.hpp) is a
schema-1 in-memory value. Capture is legal on a configured ProcessManager
in Created, Ready, Paused or Completed state, between synchronous commands
or after dispatch returns. The codec rejects Running and Failed because
a callback can have partially applied changes. The simulation itself
never receives a capture event.

[SnapshotManager](engine/include/debugger/SnapshotManager.hpp) assigns
monotonic IDs starting at 1 across the session. Metadata includes creation
order through the ID, branch, scenario, executed count, last executed
insertion ID, tick, status, kind, schema and an approximate payload size.
Multiple snapshots at the same position remain individually retrievable.
The store exposes const references, valid for its lifetime. Copies own
their values and may share only immutable storage.

## State inventory

| Owner | Captured or reconstructed state |
| --- | --- |
| SimulationEngine | Time, lifecycle, pause flag, pending heap in heap order, last issued sequence including cancelled IDs, executed payloads and outcomes. The next ID is last issued + 1. |
| Dispatcher | ProcessManager installs its fixed callbacks on construction. Scheduler presence determines whether the scheduling handlers are installed. The debugger rejects custom ready selectors. It never copies callbacks. |
| ProcessTable | Next PID and every PCB, including historical parent, program, priority, arrival, state, PC, remaining work, CPU and wait accounting, ready and dispatch times, completion, planned I/O, wakeup ID, waiting child, transitions and log indices. |
| ReadyQueue | Ordered IDs. Blocked state is represented by each PCB and its wakeup event or child wait. |
| CPU and scheduler | Current, previous and reserved PID, release, accounting and start ticks, initial PC, overhead, active deadline ID, quantum, pending decision and expiry flags, algorithm, closed slices and decisions. The six built-in policies have no additional mutable state. |
| Gantt and metrics | Derived on demand from recorded switch events, slices, current owner and PCB fields using the native scheduler functions. Ongoing intervals end at the captured tick. |
| Memory manager | Address widths, limits, geometry, policy and scope, private page tables, PFNs, permissions, accessed and dirty bits, sparse frame owners, translation and performance totals, event details, reference and fault histories. |
| Frame allocator | Reacquiring occupied PFNs in ascending order reconstructs the exact lowest-free cursor, including holes. No simulated byte array is needed. |
| TLB | Tagged lines, validity, permissions, frame, last use, capacity, global LRU sequence, hits, misses, capacity evictions and invalidations. |
| Replacement policy | Per-page load and touch order, sequence counter, optional complete Optimal trace and consumed position. The next-use index is rebuilt from the trace. |
| Debugger | The snapshot metadata identifies the branch and cursor. The session retains the recorded future, branch edits and checkpoint indexes separately so a rewind cannot destroy future inspection. |

The [serializer](engine/src/debugger/StateSerializer.cpp) reads the actual
owners through a narrow friend interface. It never copies a live PCB,
kernel, policy pointer, selector or cache reference. No execution path
uses a host clock or a random generator to drive simulation state.

## Restore and validate

The [validator](engine/src/debugger/SnapshotValidation.cpp) checks schema
and lifecycle, heap ordering, unique IDs, history time and sequence order,
clock agreement, pending deadlines, wakeups, state changes, ready membership,
CPU ownership, quantum expiration and parent-child relationships. It also
checks address-space lifetime, frame counts, forward and reverse ownership,
TLB capacity, permissions and validity, policy residency and Optimal trace
position. It folds saved references through the translation and performance
counters to check access outcomes and original faults. Explicit allocation
and cache-maintenance counts are retained separately.

The [restorer](engine/src/debugger/StateRestorer.cpp) builds a new manager
at its final address. Its dispatcher callbacks bind to that owner. The
restorer initializes the clock from zero, reinstalls the heap and log,
constructs each non-copyable PCB from its identity and program, and restores
the remaining values. It creates all destination PTE nodes before binding
TLB lines to those nodes. No simulated access, allocation notice, cache
hit or policy decision is charged for recovery. The controller takes
ownership only after restoration and any required replay succeed.

The in-memory checks guard consistency of engine-produced states. There
is no disk parser or supported import of untrusted snapshots. The API
supports direct capture and restoration outside a debugger session using
`StateCodec::capture(os)` and `StateCodec::restore(image)`. A standalone
image resumes the engine. Session history and branch navigation stay
with the controller.

## Checkpoint storage

A debugger stores the initial boundary, then one automatic checkpoint per
50 newly recorded events by default. Any positive interval works. It also
stores user checkpoints and an edited boundary for each new branch.
The nearest checkpoint index keeps the most recent ID per position and
the catalog retains all captures. No automatic checkpoints are generated
while traversing a recorded future.

The first benchmark showed repeated copies of the block pointer lists
were expensive. [FrozenLog](engine/include/debugger/FrozenLog.hpp) now
groups 32 values per immutable block and 32 completed blocks per immutable
directory. Only new blocks, a changed tail and small indexes are copied
when a prefix is known to belong to the same recording. Unchanged tails
can also be shared. Public standalone captures never assume a shared
prefix. An independent image remains valid after destroying the original
manager. Restoring materializes live vectors with spare space for the next
replay steps in the kernel, decisions and CPU slice logs.

The queue, active domain state, page tables and Optimal trace are copied
by value. Large pending workloads, many branches, or a long offline trace
can still use significant memory. The session retains checkpoints until
destruction. See [benchmarks](BENCHMARKS.md) for the measured trade-off,
including the difference between incremental and standalone capture.
