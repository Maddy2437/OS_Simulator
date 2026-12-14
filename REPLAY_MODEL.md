# Deterministic replay

## Positions and ordering

There are three coordinates for a dispatch. Execution position is the
number of events already executed. Heap sequence is a run-local insertion
ID. Tick is integer virtual time. Only position is a continuous index
into executed history. An arrival scheduled for tick 8 can have a smaller
ID than another scheduled later for tick 1. Cancellations leave gaps.

Position 0 contains the configured process images, memory and queued
inputs. The first event leads to position 1. Multiple events at the same
tick produce distinct boundaries. For historical time queries the last
recorded event at or before the requested tick wins. Use beginning() to
reach the boundary before all tick-zero work. No seek invents an idle
event for a time between dispatches.

## Execute, record and replay

1. [DebuggerController](engine/src/debugger/DebuggerController.cpp)
   starts with a detached copy of an unexecuted native scenario. Earlier
   event boundaries cannot be recovered from an already advanced input.
2. Each step uses ProcessManager::step and the original kernel. It executes
   one heap event, including its synchronous effects. A handler can post
   same-tick follow-ups. They remain separate future steps.
3. [EventReplayer](engine/src/debugger/EventReplayer.cpp) obtains the new
   record from EventLogger. It attaches the memory detail and the process
   transitions, decisions and CPU slices appended during that event.
   The branch archive preserves this projection when the live kernel log
   is restored to a shorter prefix. The archive never schedules events.
4. Seeking finds the last checkpoint with position at most the target,
   restores a fresh owner and steps to the target. A backward step is a
   seek to the preceding position. Restoring a snapshot ID uses its exact
   image. Forward replay directly from an earlier snapshot dispatches each
   intervening event, even when a closer checkpoint exists.
5. Before the recorded tip, execution must reproduce the recorded position,
   event payload, insertion ID, tick, outcome and attached changes. A
   mismatch raises an exception. A failed step restores the previous valid
   boundary. Seeking constructs a separate candidate, leaving the live
   state untouched on failure.

The [controller API](TIME_TRAVEL_DEBUGGER.md) also exposes filtered
inspection. Event subjects, related PIDs, transition owners, scheduler
participants and replacement victims are searchable. A branch keeps its
recorded future while the live simulation contains only the selected prefix.

## Replayable inputs

The Day 5 memory APIs mutate state synchronously and queue notifications.
Replaying only a MemoryAccess notice would omit the actual translation.
Use `memory.schedule_access(tick, pid, address, type)` before starting the
debugger to schedule an AccessRequested command on the same heap. The
command copies its immutable request detail, charges elapsed CPU work and
calls the normal memory pipeline at dispatch. It may generate TLB, fault,
replacement and write-back notices, followed by the result. Replaying
those notices never performs a second access.

Immediate operations performed during setup are in the initial checkpoint.
The debugger exposes a const simulation to keep later inputs explicit.
The native memory model accepts administrative references independent of
which PID owns the CPU. Invalid spaces and permission failures keep their
usual diagnostics. For Optimal, prepare the exact trace in dispatch order
before capture. Replay checks each request against the restored cursor.

## Branches

The initial branch is named main. A user may seek back, inspect the
original future, then call `branch(name, edit)`. Names must be nonempty
and unique. Supported edits add a job, terminate a process, protect a
page or schedule a memory access. Adding an access to an Optimal run is
rejected because it would change the predefined trace.

The [branch implementation](engine/src/debugger/Timeline.cpp) applies a
typed edit to a restored candidate first. On success the new branch
receives a new ID, parent ID, fork position, copied prefix of execution
rows, inherited earlier checkpoint IDs and its own checkpoint at the edit.
The parent and its original future remain selectable. Invalid edits leave
the original cursor, catalog and history intact. Branching copies the row
prefix, so its cost increases with the fork position.

The edit occurs immediately after the event at the fork position, before
any next dispatch. It consumes no event position. The edit can post notices
or cancel deadlines using the normal APIs. The checkpoint at the fork
contains the edited state. Replaying from before the fork reapplies the
typed edit exactly once. Nested edits at one position retain their order.
An edit at zero becomes part of the child's initial state. Inherited rows
keep their origin ID. New rows identify the child. Independent futures
can reuse insertion IDs, so identify a recorded row by branch and position.

Selecting a branch returns to its recorded tip. Restoring a snapshot
selects its owning branch. Seeking on a child before its fork retains the
child as the active navigation context. A new branch there inherits only
the edits through the selected position.

## Scope

This is a single-threaded in-memory debugger for built-in ProcessManager
scenarios. Arbitrary callback captures, external selectors, files, host
time, UI state and random external side effects are outside its model.
A raw SimulationEngine with custom handlers remains usable independently.
A failed dispatch is not a resumable checkpoint. There is no persistent
serialization or frontend timeline in Day 7.
