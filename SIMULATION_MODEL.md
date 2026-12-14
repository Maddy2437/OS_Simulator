# Simulation model

KERNELX is a single-threaded discrete-event simulator. A tick is a unit of
virtual time. Processing an event changes virtual time directly to its timestamp,
so an idle interval does not require a loop over empty ticks. The kernel never
reads a wall clock. Only the standalone benchmark measures elapsed time.

## Clock and events

The signed 64-bit clock starts at zero. A target at the current tick is valid.
Negative deltas and backward advances throw `std::invalid_argument`. Addition
is checked before it could overflow and throws `std::overflow_error`. Reset
starts a new run at zero. The engine does not expose a mutable clock.

Each `SimulationEvent` holds a nonnegative timestamp, a positive 64-bit unsigned
insertion sequence and a tagged `Payload`. The current alternatives are
`ProcessArrival{pid}`, `TimerInterrupt{}`, `IoRequest{pid}` and `IoCompleted{pid}`.
Every PID must be positive. These are demonstration messages. There is no process
table, I/O device model or real process execution yet.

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

## Reproducibility and future replay

Equal commands, initial callback state and deterministic handlers give equal
results. Reset keeps registrations and their captured data. Restore external
handler state separately before repeating a workload. History alone cannot
reconstruct pending work. Future replay needs a snapshot of time, pending events,
next sequence, policies, domain state and a history cursor, plus ordered inputs.
Snapshot restoration and time travel remain planned.
