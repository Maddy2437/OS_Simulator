# KERNELX architecture

The native executables and the [browser interface](docs/FRONTEND_ARCHITECTURE.md)
share the same engine. Browser execution lives in a dedicated module worker.

```mermaid
flowchart TD
    UI["React views"] --> Store["Zustand workspace"]
    Store --> Service["Typed simulation service"]
    Service --> Worker["Web Worker"]
    Worker --> Bridge["Embind session"]
    Bridge --> Debugger
    Bridge --> Analysis
    Bridge --> Run
    Engine["SimulationEngine"]
    Native["Native kernel clients"] --> Engine
    Demo["Process demo and tests"] --> Manager["ProcessManager"]
    Manager --> Table["ProcessTable"]
    Manager --> Ready["ReadyQueue"]
    Manager --> CPU["ContextSwitchManager"]
    Manager --> Engine
    CPU --> Engine
    Engine --> Clock["SimulationClock"]
    Engine --> Queue["EventQueue"]
    Engine --> Dispatcher["EventDispatcher"]
    Engine --> Logger["EventLogger"]
    Engine --> State["SimulationState"]
    Queue --> Event["SimulationEvent"]
    Logger --> Event
    Dispatcher --> Handlers["Typed callbacks"]
    Handlers --> Manager
    CLI["Scheduling CLI"] --> Run["simulate and compare"]
    Run --> Manager
    Manager --> Scheduler["Scheduler"]
    Scheduler --> Policy["ISchedulingPolicy"]
    Run --> Analysis["Gantt chart and metrics"]
    Analysis --> CPU
    Analysis --> Table
    Analysis --> Logger
    Manager --> Memory["MemoryManager"]
    Memory --> Engine
    Debugger["DebuggerController"] --> Manager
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
the variant. The browser binding uses symbolic payload tags. See the [simulation model](SIMULATION_MODEL.md) and
[browser contract](docs/ENGINE_INTERFACE.md).

## Process subsystem

The [process manager](engine/include/process/ProcessManager.hpp) owns a single
kernel instance. It registers handlers on that instance and exposes a const
view for inspection. A callback can schedule additional work through the
same engine. There is no second clock or timed queue. The diagram's return
edge from callbacks represents delivery, not another owning reference.

| Component | Responsibility |
| --- | --- |
| ProcessManager | Coordinate commands, dispatch, blocking, termination and parent notification. Register handlers for process events. |
| ProcessTable | Own stable noncopyable PCBs and issue IDs. Centralize transition validation, history and state timestamps. |
| ReadyQueue | Store only eligible PIDs in insertion order. The default selector reads the front. The optional selection callback also receives the const process table and tick. |
| ContextSwitchManager | Reserve a target, book overhead and CPU deadlines, charge elapsed work, retain CPU intervals and cancel interrupted work. |

The original standalone kernel demo still uses its own independent engine.
The process demo is a separate executable using the same library. See
[process management](PROCESS_MANAGEMENT.md) for state rules, examples and
the existing selector interface.

## CPU scheduling

The [scheduling module](engine/include/scheduler) uses the same manager
for each algorithm. The manager owns an optional Scheduler. The scheduler
owns one policy and the decision trace. The policy reads the live ready IDs
and PCB fields. It has no clock, queue, mutable PCB access or event loop.

| Component | Responsibility |
| --- | --- |
| ISchedulingPolicy | Define the ranking key, interruption rule and optional timer period. The shared scan resolves ties by ready order. |
| Scheduler | Compare the best ready candidate with an owner or reservation and record the values behind the decision. |
| ProcessManager | Coalesce decision points, update state and request CPU operations. Preserve legacy selection for clients without a Scheduler. |
| ContextSwitchManager | Track execution progress and maintain a single live CPU deadline for a block, completion or quantum. |
| gantt_chart and measure | Read CPU slices, kernel events and PCB transitions without changing execution. |
| simulate and compare | Create fresh simulations from the same immutable jobs, run within an event budget and return owned results. |

The [policy guide](CPU_SCHEDULING.md) and [measurement conventions](SCHEDULING_METRICS.md)
cover the public API. The native CLI prints results directly. The browser uses these same
metrics, decisions and Gantt segments through the WebAssembly adapter.

## Virtual memory

Every ProcessManager owns a MemoryManager. It is constructed after the
engine and holds a non-owning reference to it. The manager creates and
destroys address spaces alongside process transitions. No scheduler has
to know how to translate a page. This diagram shows ownership and the
translation path inside the [memory subsystem](MEMORY_MANAGEMENT.md).

```mermaid
flowchart TD
    Run["Paging experiments"] --> PM["ProcessManager"]
    PM --> MM["MemoryManager"]
    MM --> RAM["PhysicalMemory"]
    RAM --> Frames["FrameAllocator"]
    MM --> Spaces["VirtualAddressSpace per PID"]
    Spaces --> Table["PageTable"]
    Table --> Entry["PageTableEntry"]
    MM --> Translator["AddressTranslator"]
    Translator --> Cache["TLB by PID and VPN"]
    Cache -->|Miss| Table
    Translator -->|Bypass| Table
    Cache -->|Hit| RAM
    MM --> Fault["Demand fault handler"]
    Fault --> Frames
    Fault -->|Full| Replacement["PageReplacementManager"]
    Replacement --> Policy["FIFO, LRU or Optimal"]
    Policy -->|Eligible owners| Frames
    Translator --> RAM
    MM --> Stats["MemoryStatistics and MemoryPerformance"]
    MM --> Kernel["SimulationEngine"]
    Kernel --> History["EventLogger"]
```

| Component | Responsibility |
| --- | --- |
| MemoryConfig and typed addresses | Validate widths, page geometry and exact byte limits. Distinguish VAs, PAs, VPNs and frame IDs in C++. |
| MemoryManager | Coordinate space lifetime, mapping, permissions, access results, event details and detached snapshots. Only ProcessManager can create, replace, destroy or reset live spaces. |
| PhysicalMemory and FrameAllocator | Check frame bounds, reverse ownership and physical arithmetic. Allocate only sparse metadata. |
| VirtualAddressSpace and PageTable | Store a byte limit and single-level map per PID. An optional PFN encodes presence separately from permissions and access bits. |
| AddressTranslator | Split addresses, validate the process and range, consult the TLB or PTE, check rights and verify frame ownership before marking access bits. |
| Tlb | Cache frame and permissions by PID and VPN. Use a stable reference to the live PTE for bit updates. Invalidate lines before changing or erasing mappings. |
| PageReplacementManager | Dispatch residency changes to a policy. Score live frame owners by arrival, recency or offline next use. |
| Demand fault handler | Use the existing allocator, map and unmap paths to service a permitted reservation, recording dirty writes before frame reuse. |
| MemoryStatistics and MemoryPerformance | Count attempts, recoveries, TLB outcomes, residency and physical evictions. Capacity comes from live frame ownership. |
| PagingExperiment | Run independent process managers with the same trace. Preserve actual addresses, replacement decisions and kernel events for [analysis](PAGING_PERFORMANCE.md). |

The engine payload references a compact event description. The memory
owner holds the associated details. Only the kernel schedules work and
advances time. See [event ordering](SIMULATION_MODEL.md) for the
combined lifecycle notifications and access trace.

## Time-travel debugger

The [native debugger](TIME_TRAVEL_DEBUGGER.md) owns a private running
ProcessManager and a store of immutable checkpoints. Its read-only view
prevents unrecorded edits to the live run. A branch edit is explicit and
keeps its original future accessible. The serializer and restorer are the
two directions of StateCodec, implemented in separate translation units.

```mermaid
flowchart TD
    D["DebuggerController"] --> SM["SnapshotManager"]
    D --> R["EventReplayer"]
    D --> T["Timeline"]
    SM --> S["StateSerializer"]
    S -->|Capture| V["SimulationSnapshot"]
    V --> X["StateRestorer"]
    V --> F["StateDiff"]
    X -->|New owner| P["ProcessManager"]
    R -->|One dispatch| P
    P --> K["SimulationEngine"]
    K --> L["EventLogger"]
    L --> H["ExecutionHistory"]
    H -->|Check replay| R
    H --> T
    SM -->|Checkpoints| T
```

The [snapshot model](SNAPSHOT_DESIGN.md) holds the pending heap and its
sequence counter alongside process, CPU and memory state. Histories use
immutable blocks. Restoring rebinds the dispatcher and cached PTE references
to a new owner. The debugger consumes the same event records and Gantt
builder as the native simulator. The [replay model](REPLAY_MODEL.md)
specifies how a branch preserves previous dispatches and replays edits.

## Source layout

- `engine/include/{core,events,process,scheduler,memory,debugger}/` defines public interfaces. Implementations mirror them under `engine/src/`.
- `engine/src/demo.cpp` registers kernel scenario handlers and `engine/src/process_demo.cpp` drives process management. `engine/src/schedule.cpp` accepts scheduling experiments. `engine/src/memory_demo.cpp` exercises manual paging on a scheduled workload. `engine/src/paging.cpp` prints demand paging experiments. `engine/src/debugger_demo.cpp` verifies the five debugger experiments. `engine/tests/` and `engine/benchmarks/` link the same library.
- `frontend/src/` contains the React views, Zustand workspace, service types and worker.
- `docs/ENGINE_INTERFACE.md` describes the versioned browser contract in `bindings/wasm/`.
