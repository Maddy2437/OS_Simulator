# How rewind works

In the Time travel demo, event 42 owns a dirty frame and event 43 records the effect of a replacement. Decreasing the tick alone would leave the wrong owner, cache and counters. KERNELX restores a complete event boundary and re-executes the same commands.

```mermaid
flowchart TD
  A["DebuggerController receives seek or Back"] --> T["Resolve branch and recorded target position"]
  T --> M["SnapshotManager finds latest checkpoint at or before target"]
  M --> C["StateCodec builds and validates a fresh ProcessManager"]
  C --> E{"At requested cursor?"}
  E -->|No| R["EventReplayer dispatches one pending event"]
  R --> V{"Matches branch record and attached changes?"}
  V -->|Yes| E
  V -->|No| X["Reject candidate and retain previous live state"]
  E -->|Yes| L["Install restored owner and cursor"]
  L --> S["Capture manual checkpoint or inspect current state"]
  S --> D["Compare two snapshots using StateDiff"]
```

## What crosses a snapshot boundary

- The kernel image includes time, lifecycle, pending heap, sequence counter and the completed event prefix. Restored objects bind their own handlers.
- Process images include the next PID, program counter, remaining demand, transitions, relationships, waits, ready order, current and reserved owners, deadline identity, pending expiry, accounting, quantum, decisions and slices.
- The memory image includes frame owners, sparse private page tables, permissions and flags, tagged TLB entries and ages, replacement order, Optimal trace and cursor, statistics, request details, faults and references. Reconstruction rebinds cache metadata to restored entries.
- Branch and cursor identify the image. The controller keeps future records and branch edits separately. A browser fork adds a job, leaving the original branch available. Selecting a branch returns to its tip. Restore by snapshot ID returns to the precise captured position on its owning branch.

## Cost and guarantees

[State serialization](../engine/src/debugger/StateSerializer.cpp) copies active state by value. [FrozenLog](../engine/include/debugger/FrozenLog.hpp) shares immutable history blocks of 32 entries grouped into directories of 32 blocks for related checkpoints. [Restoration](../engine/src/debugger/StateRestorer.cpp) materializes mutable vectors. The browser captures every 25 new events plus manual saves and branch boundaries. The native default is 50. A normal nearest-checkpoint seek replays fewer than one interval of events, in addition to reconstruction. Explicit forward stepping still executes every intervening event.

The engine checks recorded outcomes and associated transitions, decisions, CPU slices and memory details. State comparison provides structured changes across processes, CPU, frames, mappings and cache. It is a diagnostic view. Tests also compare restored images and complete projected results. No persistent disk archive is provided.

[Snapshot details](../SNAPSHOT_DESIGN.md) · [Replay contract](../REPLAY_MODEL.md) · [Native tests](../engine/tests/replay_integration_tests.cpp) · [Measured costs](PERFORMANCE_BENCHMARKS.md)
