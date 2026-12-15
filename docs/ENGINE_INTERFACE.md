# Browser engine interface v1

The [typed service](../frontend/src/services/simulation.ts) owns the command
queue. The [module worker](../frontend/src/services/engine.worker.ts)
constructs one Embind `Session` and calls `request(op, command)`.
[Types](../frontend/src/services/types.ts) cover commands, capabilities,
state, event details, comparison results, replies and errors. The worker
correlates requests by ID. The native adapter returns detached objects and
arrays that the worker sends by structured clone.

The previous JSON proposal has been superseded. This bounded interface uses
safe integer numbers for tick, position, sequence, PID, addresses, snapshot
and branch identifiers. It checks input bounds and rejects unsafe integer
projections. A future unbounded API must provide lossless 64-bit transport.
No native object handle or heap address enters the component tree.

| Command | Behavior |
| --- | --- |
| `capabilities` | Protocol version 1, native policy lists and supported feature flags |
| `load` | Validate a scenario, construct its jobs and timed references, reserve referenced pages, prepare an Optimal trace if needed, start the debugger and optionally run through a preview tick |
| `advance`, `back` | Execute 1–512 native steps or return to the preceding event boundary |
| `state` | Return the complete projection including recorded history |
| `seek`, `time` | Seek to an executed position or the last recorded event through an inclusive tick |
| `checkpoint`, `restore` | Create a manual checkpoint or restore a snapshot and its owning branch |
| `fork`, `select` | Add a job on a new branch at the cursor or select an existing branch tip |
| `diff` | Compare two native snapshots and project before and after fields including executed and pending event counts |
| `compare` | Run the six native algorithms independently on the applied job set |
| `belady` | Run the built-in trace under three policies with three and four frames |
| `probe` | Execute a read, write or instruction check on a restored temporary copy |

Successful replies contain `ok` and `value`. A state reply also carries a
history offset inside the value. Offset zero replaces all event rows.
A positive offset must match the stored history length, even after a backward
seek. The service retains this history and exposes the live cursor separately.
Use `state.events.slice(0, state.position)` for the live prefix. Event sequence
is insertion order and can differ from chronological execution position.

The service implements `run` by chaining bounded native advances. `pause`
stops issuing them, and `reset` loads the same inputs without preview.
`getCurrentState`, `getEventHistory`, `stepForward`, `stepBackward`,
`seek`, `createCheckpoint` and `restore` wrap the protocol. Inspect
`processes`, `memory.spaces`, `memory.frames` and `memory.tlb` together from
one confirmed state. Changing the scheduler starts a new session.

Errors use `INVALID_INPUT` for rejected fields or positions, `ENGINE` for
other native exceptions, and `LOAD` for module or worker failure. The service
also checks protocol version and history continuity. Reset or reload after
an unexpected runtime failure. The bridge offers no general rollback of
partially completed batches.
