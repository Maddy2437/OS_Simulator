# KERNELX frontend architecture

The browser runs the C++ simulator locally. The app has one active scenario,
one worker and one native debugger session. Each view observes the same
execution position. No account, API key or application server is needed.

## Day 8 compatibility audit

The starting point was clean `main` at
[`a22c504`](https://github.com/Maddy2437/OS_Simulator/commit/a22c50458f2b845d810b60f61d966248969626c3).
The existing React shell had hash routing, a guide, disconnected event log
and module previews. There was no compiled browser adapter.
The native baseline passed in Debug and Release. The counts below partition
the 200 tests by milestone.

| Feature | Verified C++ implementation | Native tests passed | Browser integration on Day 8 |
| --- | --- | ---: | --- |
| Simulation kernel | SimulationEngine, ordered queue, clock, logger | 40 | Playback, virtual time, execution cursor, event records |
| Process management | ProcessManager, PCB transitions, ready queue and I/O | 37 | Job configuration, process list, CPU and transition histories, address spaces |
| CPU scheduling | Scheduler, six policies, gantt_chart, measure, compare | 34 | Scaled chart, per-job metrics, decision explanations and independent runs |
| Virtual memory | MemoryManager, AddressTranslator, page tables, frames | 32 | Owner and permission inspection, isolated translation probes |
| TLB and replacement | Tagged LRU cache, demand paging, FIFO, LRU, Optimal | 29 | Access history, dirty victims, invalidations and Belady comparison |
| Time travel | DebuggerController, SnapshotManager, EventReplayer, StateDiff | 28 | Single-event steps, seek, checkpoints, comparisons and job branches |

The app exposes a subset of native commands. See [limits](KNOWN_LIMITATIONS.md)
for the precise scope.

## Data flow

```mermaid
flowchart TD
    UI["React views"] --> Store["Zustand workspace"]
    Store --> Service["Typed simulation service"]
    UI -->|Read-only queries| Service
    Service --> Worker["Module worker"]
    Worker --> Adapter["Embind session"]
    Adapter --> Debugger["DebuggerController"]
    Debugger --> Manager["ProcessManager"]
    Manager --> Kernel["SimulationEngine"]
    Manager --> VM["MemoryManager"]
    Manager --> CPU["Scheduler"]
    Adapter -->|Detached values| Worker
    Worker -->|Reply by request ID| Service
    Service -->|State and event delta| Store
```

- [App](../frontend/src/App.tsx) selects the page from the hash. The shell
  owns navigation, status, scenario selection and transport controls.
- [Workspace](../frontend/src/store/workspace.ts) separates connection phase,
  capabilities, applied configuration, confirmed state, playback intent,
  errors and UI selection. A revision check discards superseded updates.
  A new session resets PID and event selection and remounts the page.
  A branch change also expires branch-local draft and comparison state.
- [Service](../frontend/src/services/simulation.ts) serializes commands,
  handles typed errors and appends history deltas. Its worker owns the
  module and Embind instance. React receives plain values only.
- [Views.cpp](../bindings/wasm/Views.cpp) projects the live process table,
  native scheduling metrics, frame ownership, PTEs, translations, reference
  records, checkpoints and typed state differences.
  [Session.cpp](../bindings/wasm/Session.cpp) validates commands and runs the
  debugger. Native libraries have no React or DOM dependency.

## Performance boundaries

Play requests bounded batches. Between batches the service yields for pacing.
One step executes one native event. The kernel decides whether the clock
advances. Pause cancels subsequent batches. A batch in flight may finish.
The double arrow submits up to 512 events at once until there is no work.
Back and seek recover native state and replay from checkpoints.

Within a branch the service receives only new event rows. The full recorded
future remains available for replay. Live event views end at the cursor.
Loading, changing branch and explicit full-state requests replace history.
The current projection still copies the process rows, CPU segments, memory
references and checkpoint metadata. The input limits bound the size of these
collections. The event table renders 20 rows per page. The workbench uses
horizontal scrolling, CPU chart zoom and a memoized workload editor.

## Adding a scenario

1. Add a named `Scenario` to [scenarios.ts](../frontend/src/pages/scenarios.ts).
   Use `job(name, arrival, burst, priority, ioAfter, ioDuration)` and ordered
   `access(tick, pid, byteAddress, operation)` inputs. Jobs receive PIDs
   in array order starting at one.
2. Select an advertised policy and positive quantum. Check the
   [input ranges](KNOWN_LIMITATIONS.md) and supply only workload inputs.
3. Run the real-module suite. Add exact expected addresses, transitions or
   scheduling values in tests. Check the new choice in the scenario selector.

See [interface](ENGINE_INTERFACE.md), [views](UI_COMPONENTS.md),
[build](WASM_INTEGRATION.md) and [tests](FRONTEND_TESTING.md).

## Release interface

The first keyboard Tab reveals **Skip to simulation**. Quick guide uses a native dialog with seven workload buttons sourced from the same array as the scenario selector. Choosing a preset clears the previous session. The opening preview is exclusive to startup. The six views use fragment navigation, so refreshing a view loads the same static entry point and a fresh simulation. [Smoke coverage](../frontend/tests/smoke.py) includes keyboard selection and reset. [Deployment checks](../frontend/tests/site.py) cover a project subdirectory and refresh.
