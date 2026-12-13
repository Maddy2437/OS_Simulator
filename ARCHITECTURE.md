# KERNELX architecture

The native demo and the dashboard are separate entry points. The solid arrows show
current dependencies. Dashed arrows show the proposed browser integration and
future kernel services. The demo and tests can run without Node or Emscripten.

```mermaid
flowchart TD
    UI["React dashboard"] --> Store["Zustand UI preferences"]
    UI -.-> Service["TypeScript engine service"]
    Service -.-> Bridge["WASM adapter"]
    Bridge -.-> Engine["SimulationEngine"]
    Native["Demo and GoogleTest"] --> Engine
    Engine --> Clock["SimulationClock"]
    Engine --> Queue["EventQueue"]
    Queue --> Event["SimulationEvent"]
    Engine --> History["Processed event history"]
    Engine -.-> Dispatcher["EventDispatcher"]
    Dispatcher -.-> Domains["Process, scheduler and memory modules"]
    Engine -.-> Snapshot["SnapshotManager"]
```

## Boundaries and ownership

| Module | Responsibility | Day 1 |
| --- | --- | --- |
| SimulationEngine | Own the clock, queue and history by value. Validate scheduling against current time and process one event at a time. | Implemented |
| SimulationClock | Keep nonnegative ticks monotonic within a run. Check additions before signed overflow. | Implemented |
| SimulationEvent | Carry a timestamp, sequence and type-specific payload. | Implemented |
| EventQueue | Assign run-local identifiers and order pending events. | Implemented |
| EventDispatcher | Route each event to the correct domain handler and return follow-up scheduling requests. | Planned |
| SimulationState | Bundle domain data and reproducible configuration for an engine instance. | Planned |
| EventLogger | Record causes, decisions and effects for inspection. Today's history contains processed input events only. | Planned |
| ProcessManager | Own the process table, validate lifecycle transitions and model simulated system calls. | Planned |
| Scheduler | Choose a runnable process via a policy, keeping ready-queue order explicit. | Planned |
| MemoryManager | Manage mappings, frames, TLB entries and page replacement metadata. | Planned |
| SnapshotManager | Capture and restore coherent engine states, including tie-breaking counters. | Planned |
| MetricsCollector | Derive metrics from transitions and virtual durations without influencing scheduling. | Planned |

No singleton owns simulation state. A future dispatcher should pass a restricted
view of state to each domain handler. Handlers should return requested events to
the engine instead of manipulating its clock or queue. The browser adapter will own
the native instance and translate values at its boundary. See the
[proposed wire contract](docs/ENGINE_INTERFACE.md).

## Source layout

- `engine/include/{core,events}/` contains public headers. Implementations mirror them in `engine/src/`.
- `engine/src/demo.cpp` is the only native CLI. Tests link the same library.
- `frontend/src/` contains navigation, pages, components, styles and UI preferences.
- `docs/` contains design specifics and the Day 1 verification record.

The planned process, scheduler, memory, debugger, benchmarks, bindings, scenarios,
CI and unused frontend module directories have no implementation yet. Git
doesn't track empty directories. Add their first files when the corresponding
milestone begins.
