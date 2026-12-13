# Simulation model

## Invariants

A new engine starts at tick 0 with empty pending work and history. Time is an
`int64_t`. The clock accepts the current tick or a later one. Negative deltas
and backward targets throw `std::invalid_argument`. Addition is checked before
execution and throws `std::overflow_error` if it would exceed the limit.

A `SimulationEvent` is a value with a nonnegative timestamp, a positive
`uint64_t` sequence and either `ProcessArrival{pid}` (positive integer ID) or
`TimerInterrupt{}`. The variant encodes the type. No process is created or
preempted by these markers yet.

## Operations

1. `schedule(at, payload)` rejects the past. The queue accepts a timestamp and
   payload only, so callers cannot inject duplicate sequence numbers. A successful
   insertion gets the next ID, starting at 1. Exhaustion throws before wraparound.
2. `peek()` borrows the smallest (timestamp, sequence) event until queue mutation.
   It returns a null pointer if empty. `pop()` returns an optional value.
3. `step()` appends the next event to history, advances time directly to its tick
   and removes that event. Allocating the history entry first avoids losing work
   if allocation fails. With no pending work, the result is empty and state is unchanged.
4. `run()` repeats step until empty and returns the number processed by that call.
   More work can be scheduled after draining. A same-tick insertion follows all
   already queued events at that tick.
5. `reset()` clears pending and processed events, restores time to zero and restarts
   sequence assignment. It discards the prior run.

The engine exposes history by const reference. Copy entries before further
mutations if they must survive reallocation or reset. With n pending and h
processed events, storage is O(n + h). A step costs O(log n) amortized including the
history append. Running a fixed batch costs O(n log n).

## Replay design, planned

Today's history is an ordered record of processed events. It cannot reconstruct
pending work on its own. A future snapshot must capture the current tick, pending
events, sequence counter, policy configuration, domain state and history position.
Restore a coherent snapshot and replay intervening input commands in their original
order. Moving the live clock backward in isolation would violate the queue invariants.
