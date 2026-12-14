# Simulation model

KERNELX is a single-threaded discrete-event simulator. A tick is a unit of
virtual time. Processing an event changes virtual time directly to its timestamp,
so an idle interval does not require a loop over empty ticks. The kernel never
reads a wall clock. Only the benchmark harnesses measure wall time.

## Clock and events

The signed 64-bit clock starts at zero. A target at the current tick is valid.
Negative deltas and backward advances throw `std::invalid_argument`. Addition
is checked before it could overflow and throws `std::overflow_error`. Reset
starts a new run at zero. The engine does not expose a mutable clock.

Each `SimulationEvent` holds a nonnegative timestamp, a positive 64-bit unsigned
insertion sequence and a tagged `Payload`. The original alternatives are
`ProcessArrival{pid}`, `TimerInterrupt{}`, `IoRequest{pid}` and `IoCompleted{pid}`.
Every PID must be positive. The process subsystem also uses ProcessEvent,
ContextSwitchCompleted, CpuDispatch, CpuSliceEnded, SchedulingPoint, QuantumExpired and MemoryEvent. These model virtual
processes. No host process creation or physical I/O occurs.

## Scheduling rules

1. The engine rejects a timestamp earlier than `now()`. The lower-level queue
   validates nonnegative timestamps independently of engine time.
2. Only the queue issues sequence numbers. Its API accepts payloads and times,
   never caller-assigned IDs. The first successful insertion receives 1. Invalid
   attempts do not consume IDs. Exhaustion throws before wraparound. Identical
   inputs are separate events. Draining does not restart numbering.
3. The min-heap compares the pair (timestamp, sequence) lexicographically. An
   event scheduled at the current tick by a callback joins the back of that
   tick's pending work, before any later tick. This holds across payload types.
4. An empty `peek()` returns a null pointer. A nonempty result is borrowed only
   until the next queue mutation. `pop()` returns an optional value.
5. Before calling a handler the engine opens its log record, removes the event
   by value, then advances time. The handler sees the new time and a pending
   count excluding itself. It can enqueue work without invalidating its input.

With n pending and h attempted events, storage is O(n + h) excluding handler
state. Queue inspection is O(1), insertion and removal are O(log n) and appending
a record is amortized O(1). A fixed batch takes O(n log n) plus handler costs.

### Cancellation

`cancel(sequence)` removes pending work by run-local sequence number. It returns
false for unknown, already executing, delivered or previously cancelled IDs.
A cancellation never advances time, rewinds a sequence number or creates an
execution record for discarded work. Outside a callback, cancelling the last
pending event completes the kernel. A command replacing that event schedules
its same-tick notification first to preserve the pause boundary. In a handler
the engine stays Running until the handler returns. Failed requires reset.

The same min-heap now uses the standard vector heap algorithms. Successful
cancellation searches by sequence and rebuilds the heap in O(n). Ordinary
insertion, pop and comparison rules are unchanged.

## Process events

All events pass through the Day 2 dispatcher, with a single engine log. Each
process tracks the zero-based indices of delivered events addressed to it.
A `ProcessEvent` notification carries a typed PID, a `ProcessKind` tag and an
optional related PID. Other payloads drive timed actions directly.

| Payload or notification | Effect |
| --- | --- |
| ProcessCreated | The manager has allocated a New PCB, possibly for a future arrival. |
| ProcessArrival → ProcessAdmitted | Arrival transitions New to Ready. Admission records queue entry. |
| ContextSwitchStarted → ContextSwitchCompleted → CpuDispatch | Reserve the target, advance through the configured delay, then restore and start the selected process. |
| ProcessDispatched | Record the new owner. The owner has a pending CPU deadline. |
| SchedulingPoint | Charge elapsed work and make one policy decision after queued same-tick triggers. |
| QuantumExpired | Deliver the RR timer interrupt, mark expiry and request a scheduling point. |
| CpuSliceEnded | Charge elapsed CPU time and perform the planned I/O request or natural exit. |
| ProcessPreempted | The old endpoint was consumed or cancelled and the PID returned to the queue tail. |
| IoRequest → ProcessBlocked | Record a block, save context and schedule the completion. A child wait also emits ProcessBlocked. |
| IoCompleted → ProcessUnblocked | The completion checks the blocked PID and deadline, then readies the process. Child exit can also unblock a parent. |
| ProcessTerminated | An exit, kill or rejection has closed the PCB. Matching parent waits are released. |
| ContextSwitchCancelled | A reserved target was terminated before dispatch and its deadline removed. |
| ProcessForked, ProgramReplaced, ChildWait | Record the educational calls. Fork and wait identify the related child. |
| TimerInterrupt | In process simulations, update CPU accounting and request pause at the event boundary. |

State mutations for synchronous commands occur before their queued notices are
delivered. An idle CPU with ready work makes its next selection inside a kernel
handler. When several actions share a timestamp, sequence order still wins.
The [process model](PROCESS_MANAGEMENT.md) specifies tie cases, time accounting,
kill behavior and the simplified calls.

## Memory events

The immediate [memory operations](MEMORY_MANAGEMENT.md) follow the process
command model. An operation changes state synchronously and queues facts
at the current integer tick. The normal insertion sequence orders them
behind older work at that tick. A paused run stays paused. Use step,
run or resume to deliver the notices. Accesses, faults and allocation
cost zero virtual ticks. The memory handler charges only elapsed CPU
time, so multiple same-tick notifications cannot charge CPU work twice.

| Operation | Kernel history with manual mapping and caching disabled |
| --- | --- |
| Create or fork | ProcessCreated carries AddressSpaceCreated before the new PID's arrival. |
| Reserve, map or combined allocation | PageAllocated records a reservation. PageMapped records the resident PTE. The combined call emits both in that order. |
| Protect | PermissionsChanged contains the updated PTE. |
| Access | MemoryAccess carries a result reference. Failure adds PageFault. A denied access also adds PermissionViolation for the same fault. |
| Unmap or free | PageUnmapped preserves the former resident entry. PageFreed records the released reservation. A free emits only the applicable notices. |
| Exit, rejection or kill | Free every entry in ascending VPN order. ProcessTerminated carries AddressSpaceDestroyed. |
| Exec | ProgramReplaced precedes old-page cleanup, AddressSpaceDestroyed and AddressSpaceCreated. The PID survives. |
| Reset | Discard the run, including its pending work and detail references. |

Use `memory_kind(event.payload())` to inspect memory facts. Creation and
termination each commit the PCB and address-space change in one typed
ProcessEvent. This preserves the original scheduler order and process
demo's 36 events. Other notices use MemoryEvent. For a standalone notice,
`os.memory().detail(notice)` returns the immutable detail, such as a page
change, translation, TLB entry, reference, replacement or exec limit at the time of the operation. The subject identifies
the attempted PID even if it never existed. InvalidSpace remains in the
kernel trace without attaching to a PCB created later.

The detail index is local to the run. Copy details together with events
before reset. The index refers to immutable data and has no scheduling
role. Memory operations never create a second clock or queue. A rejected
mapping or exhausted allocation emits no successful mapping notification.

### Scheduled memory requests

`MemoryManager::schedule_access` queues AccessRequested at a specified
tick in the existing heap. Its immutable detail carries the VA and access
type. The event envelope carries the PID. At dispatch, the handler accounts
for elapsed CPU time and executes the existing memory access pipeline.
MemoryAccess and other result notices are queued at the same tick with
later insertion IDs. Only the request executes the operation. Invalid or
terminated PIDs produce the normal InvalidSpace fault. Negative or past
times, nonpositive IDs and invalid access types are rejected on submission.

### Demand and TLB notices

With caching or demand mode enabled, each initial Success or NotPresent
emits PageReference with the per-run sequence, PID, VA and operation.
TlbHit or TlbMiss carries the initial translation when a lookup occurred.
Invalid PIDs and out-of-range bytes bypass lookup. A denied or unallocated
access can have a TLB notice but no PageReference. Its MemoryAccess,
PageFault and optional PermissionViolation follow the manual order.

For an eligible demand fault, the following list gives insertion order.
All facts use the same tick and the usual kernel sequence IDs.

1. PageReference, optional TlbMiss and PageFault. The fault records the
   original absence. Its translation has no physical address.
2. With a victim, emit DirtyPageWriteBack if dirty, TlbInvalidated if
   cached, PageUnmapped, PageEvicted and PageReplacement. Eviction and
   write-back identify the old owner. Replacement identifies the requester.
   All three replacement details include both pages, PFN, policy and dirty flag.
3. PageMapped and PageLoaded record the incoming mapping. Explicit maps
   also emit PageLoaded in this mode. A failed service skips eviction,
   mapping and cache insertion.
4. On a successful cache miss, emit TlbEntryEvicted only for capacity
   displacement, then TlbEntryInserted. Retry makes no second lookup.
5. MemoryAccess records the final translation and resolution, including
   Exhausted or NoEligibleVictim when the page remains absent.

A permitted resident hit emits PageReference, optional TlbHit and
MemoryAccess. A resident TLB miss also follows step 4. Invalidation
precedes protection changes, unmapping and release. Exec and teardown
remove all owner lines in VPN order before page cleanup. Flushing all
lines uses PID then VPN order. These notices consume zero ticks.

The [experiment runner](PAGING_PERFORMANCE.md) uses existing timer
interrupts to pause for each request. It copies the run's immutable
details alongside the kernel history so an event index remains usable
after the process manager goes out of scope.

## CPU scheduling at a shared timestamp

The [six scheduling policies](CPU_SCHEDULING.md) preserve the heap order
(time, sequence). The scheduler does not assign event-type priorities.
For a workload submitted before the run, the following rules apply.

1. The first eligible trigger requests one SchedulingPoint at the current tick.
   Older queued events run first. The manager accounts elapsed CPU work once
   at each delivery. Subsequent events at the same tick add zero CPU time.
2. Arrivals and I/O completions append in delivery order. A preloaded arrival
   precedes a dynamically booked wakeup at the same tick. A natural endpoint
   closes its slice. Completion and I/O take precedence over equal quantum
   lengths because the CPU books only one endpoint.
3. RR requeues the expired owner at the decision point, after those arrivals
   and wakeups. SRTF and preemptive priority can displace a running process
   only on strict improvement. Premature interruption cancels its old endpoint.
4. An idle selection reserves the winner. During overhead no CPU time accrues.
   At switch completion the preemptive ranked policies can redirect using
   the updated queue, including arrivals already queued for that tick.
   CpuDispatch removes the actual recipient from Ready. A zero-cost switch
   follows the same sequence with no elapsed ticks.

A command inserted while stepping joins the sequence at the time it is
submitted. It cannot change earlier decisions retroactively. A pause timer
and RR expiry are distinct payloads. The legacy process demo keeps its
immediate selector, so its original event order remains reproducible.

## Dispatch

```cpp
kernelx::SimulationEngine engine;
engine.initialize();
engine.dispatcher().register_handler<kernelx::IoRequest>([&](const auto& request) {
    engine.schedule(engine.now(), kernelx::IoCompleted{request.pid});
});
engine.schedule(3, kernelx::IoRequest{7});
engine.run();
```

The request is handled and the completion is recorded as unhandled at tick 3.
Each type has one callback slot. An empty callback or duplicate registration
throws. Use `unregister_handler<T>()` to remove the current handler. It returns
false if absent. Removal during a callback takes effect on later dispatches.
The dispatcher holds the current callable alive through its return. Callback
arguments are borrowed only for the duration of the call.

The variant prevents invalid event tags at the native API. A supported payload
without a handler yields `Unhandled` and the engine continues. A future adapter
must reject unknown external tags before constructing a payload.

## Lifecycle

```mermaid
stateDiagram-v2
    [*] --> Created
    Created --> Ready: initialize or schedule
    Ready --> Running: execute
    Running --> Paused: boundary with work left
    Paused --> Running: resume or execute
    Running --> Completed: queue empty
    Running --> Failed: exception
    Completed --> Ready: schedule
    Ready --> Created: reset
    Paused --> Created: reset
    Completed --> Created: reset
    Failed --> Created: reset
```

| Operation | Contract |
| --- | --- |
| `initialize()` | Only valid in Created. The first execution or successful schedule initializes implicitly for Day 1 callers. |
| `schedule(t, payload)` | Valid except in Failed. Reopens Completed as Ready, keeping time, history and the next ID. Scheduling during Paused leaves it paused. |
| `step()` | Attempts exactly one pending event. Returns the event or an empty optional if none. With work left it yields Paused. |
| `run_for(n)` | Runs at most n events. Zero is invalid. A positive limit provides a stopping point even for same-tick cycles. |
| `run()` | Executes until the queue empties, a handler requests pause or an exception escapes. A continually replenished queue may never drain. |
| `pause()` | Only valid while Running. A handler requests a stop after it returns. If it was the last event, Completed wins. |
| `resume()` | Only valid in Paused. Continues with the behavior of run. |
| `reset()` | Valid outside Running. Clears queue, history, clock, pause request and sequence counter. Returns to Created and retains registered callbacks. |
| `state()` | Returns status, current tick, pending count and attempts including the active or failed event. This value cannot restore the engine. |

Run, resume and bounded runs return the number of events consumed by that call
on success. Execution on an empty queue completes immediately. Further execution
in Completed is an empty operation. Nested execution and invalid lifecycle
operations throw `std::logic_error`. Use the engine from one thread. For a UI
that must remain responsive, execute a bounded batch per turn instead of calling
pause from a second thread.

## History and failures

`history()` preserves the Day 1 const event vector. Copy elements before further
mutations if they must survive reallocation or reset. `log().at(i)` returns a
copy of the record at zero-based index i. The record contains one-based execution
order, the event with its sequence, time and typed metadata, and an outcome.
Out-of-range reads throw. An active record starts as Executing and becomes
Handled, Unhandled or Failed. Only virtual timestamps enter the log.

A handler exception marks the record and engine Failed and rethrows the original
exception. The event remains consumed and the clock stays at its tick. Pending
events, including already scheduled follow-ups, remain available for counting.
No changes to captured handler state are rolled back. Execution and scheduling
are blocked until reset. If allocating a log record fails, the queue and clock
are untouched and execution also stops in Failed.

## Historical execution and replay

[Time travel](TIME_TRAVEL_DEBUGGER.md) operates at stable event boundaries.
The debugger owns a configured, unexecuted process scenario. Its initial
checkpoint contains all queued inputs, including arrivals, timers and
scheduled memory requests. One step executes one kernel event with all
its synchronous changes. Follow-ups still on the heap are pending.

The live EventLogger always ends at the execution cursor. Position zero
precedes tick-zero dispatches. At position n the first n kernel records
are visible. A separate read-only branch projection preserves the recorded
future, with decisions and transitions derived from each actual dispatch.
A timestamp search includes all recorded events at that tick. An insertion
ID search identifies one exact dispatch, even across same-tick events
and gaps caused by cancellation.

A seek creates a new manager from the nearest earlier or equal checkpoint,
then executes the remaining events through the usual dispatcher. The
ordinary clock stays monotonic within every forward run. A mismatch raises
an error and cannot append a second future to the original recording.
Typed edits create a branch. See [snapshot validation](SNAPSHOT_DESIGN.md)
and [replay boundaries](REPLAY_MODEL.md) for details.

The standalone kernel still allows arbitrary callbacks. Reset preserves
their registrations but cannot reconstruct external captured state. The
debugger supports the built-in process dispatcher and scheduling policies.
