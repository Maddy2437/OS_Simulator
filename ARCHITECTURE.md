# KERNELX architecture

The native simulator and React dashboard have independent entry points. Solid
arrows describe current dependencies. Dashed arrows mark planned integration.

```mermaid
flowchart TD
    UI["React dashboard"] --> Store["Zustand UI preferences"]
    UI -.-> Service["TypeScript engine service"]
    Service -.-> Bridge["WASM adapter"]
    Bridge -.-> Engine["SimulationEngine"]
    Native["Demo, tests and benchmark"] --> Engine
    Engine --> Clock["SimulationClock"]
    Engine --> Queue["EventQueue"]
    Engine --> Dispatcher["EventDispatcher"]
    Engine --> Logger["EventLogger"]
    Engine --> State["SimulationState"]
    Queue --> Event["SimulationEvent"]
    Logger --> Event
    Dispatcher --> Handlers["Typed callbacks"]
    Handlers -.-> Domains["Process, scheduler and memory modules"]
    State -.-> Snapshot["SnapshotManager"]
```

## Ownership and execution

The engine owns the clock, queue, dispatcher and logger by value. It is
noncopyable and nonmovable because callbacks can capture its address. The
engine operates synchronously on one thread. A handler may enqueue follow-ups
or request a pause. It cannot reset or run the engine recursively.

| Component | Current responsibility |
| --- | --- |
| SimulationEngine | Enforce lifecycle and scheduling rules. All execution paths share one bounded loop. |
| SimulationClock | Check monotonic integer ticks, deltas and overflow. |
| SimulationEvent | Encapsulate validated time, sequence and a tagged payload. |
| EventQueue | Assign run-local insertion IDs and store a min-heap ordered by time and ID. |
| EventDispatcher | Match payload alternatives to callbacks, support removal and propagate exceptions. |
| SimulationState | Return a small value describing current status, time, pending work and attempts. Counts are derived from their owners. |
| EventLogger | Store attempted events and outcomes. Return ordered records by value and a read-only event history. |

To add an event, extend the variant with a default-constructible payload type,
add validation for any new invariants, update exhaustive visitors such as the
demo formatter and register its handler. The dispatcher derives its slots from
the variant. A future binding should use stable symbolic tags rather than internal
variant indices. See the [simulation model](SIMULATION_MODEL.md) and
[proposed wire contract](docs/ENGINE_INTERFACE.md).

## Planned subsystems

| Component | Responsibility |
| --- | --- |
| ProcessManager | Own process control blocks, lifecycle transitions and simulated system calls. |
| Scheduler | Select runnable processes according to an explicit policy. |
| MemoryManager | Manage mappings, frames, TLB entries and replacement state. |
| SnapshotManager | Capture and restore complete kernel and domain state, including pending work and sequence counters. |
| MetricsCollector | Derive metrics from transitions and virtual durations without affecting ordering. |

## Source layout

- `engine/include/{core,events}/` defines public interfaces. Implementations mirror them under `engine/src/`.
- `engine/src/demo.cpp` registers scenario handlers. `engine/tests/` and `engine/benchmarks/` link the same library.
- `frontend/src/` contains the dashboard, setup guide and UI preferences. It currently has no connection to the native library.
- `docs/ENGINE_INTERFACE.md` is a future contract. The browser service and WASM bindings remain unimplemented.
