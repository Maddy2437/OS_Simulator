# KERNELX architecture

The simulation has one authoritative timeline per branch. A user action crosses the worker boundary as a command. The UI receives a projection at a completed event boundary. Native tools link the same engine without the web adapter.

```mermaid
flowchart TD
  UI["React views and hash navigation"] <-->|"intent and confirmed state"| Store["Zustand workspace"]
  UI -->|"inspection"| Service["Typed simulation service"]
  Store <-->|"commands and replies"| Service
  Service <-->|"structured clone with request ID"| Worker["ES module worker"]
  Worker <-->|"Embind values"| Web["WASM Session and Views"]
  Web <-->|"steps and snapshots"| Debug["DebuggerController"]
  CLI["Native demos and GoogleTest"] --> Debug
  Debug --> Process["ProcessManager"]
  Process <-->|"events and callbacks"| Kernel["SimulationEngine"]
  Process --> CPU["Scheduler and CPU accounting"]
  Process --> Memory["MemoryManager"]
  Memory -->|"requests and notices"| Kernel
```

## Responsibility boundaries

| Owner | Mutable data | Read path |
|---|---|---|
| [Kernel](../engine/src/core) | Clock, lifecycle, dispatch queue and outcomes | Event logger and branch archive |
| [Process manager](../engine/src/process) | PID sequence, PCBs, ready order, blocked state, CPU owner and deadlines | Process rows and transitions |
| [Scheduling](../engine/src/scheduler) | Policy configuration and decision history | Native Gantt and metrics functions |
| [Memory](../engine/src/memory) | Address spaces, frame ownership, cache, replacement scores, counters | Page and frame views, reference rows |
| [Debugger](../engine/src/debugger) | Cursor, branches, checkpoints and recorded futures | Timeline, filtered records and state comparison |
| [Browser adapter](../bindings/wasm) | Session, loaded inputs and projection offsets | Versioned replies to worker requests |

The main thread owns draft jobs, navigation, selection, playback intent and confirmed projections. A comparison creates independent runs. A probe uses an isolated state copy. Neither edits the selected history. The backend is compiled into the page's worker. Only static assets need hosting.

## Reading paths

- For the exact order of events, follow [simulation semantics](SIMULATION_MODEL.md) and [CPU and memory paths](ENGINE_DESIGN.md).
- For rewind, see [debugger design](DEBUGGER_DESIGN.md) and the [snapshot schema](../SNAPSHOT_DESIGN.md).
- For a browser request, see [frontend architecture](FRONTEND_ARCHITECTURE.md), [WASM integration](WASM_INTEGRATION.md) and [the interface](ENGINE_INTERFACE.md).
- For trade-offs and alternatives, see [technical decisions](TECHNICAL_DECISIONS.md). The [root architecture notes](../ARCHITECTURE.md) retain earlier milestone details.
