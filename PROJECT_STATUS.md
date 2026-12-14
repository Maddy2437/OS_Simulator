# KERNELX project status

**Day 7 of 10 · 14 December 2026 · Time-travel debugger**

| Item | Verified result |
| --- | --- |
| Repository | [Maddy2437/OS_Simulator](https://github.com/Maddy2437/OS_Simulator), public, branch `main` |
| Code and tests | [c8364fc7194207423713adb2e534001039cddeb2](https://github.com/Maddy2437/OS_Simulator/commit/c8364fc7194207423713adb2e534001039cddeb2) |
| Published implementation and technical guides | [37c1af1208aef1a8dbae86adacb00890282b1564](https://github.com/Maddy2437/OS_Simulator/commit/37c1af1208aef1a8dbae86adacb00890282b1564) |
| Current tip including handoff | [Main history](https://github.com/Maddy2437/OS_Simulator/commits/main/) or `git rev-parse origin/main` after fetching |
| Native | Debug, Release, tests-off Release and a fresh Release export of the published implementation passed. |
| Tests | 200/200 GoogleTests in 44 suites passed in Debug, Release, ASan/UBSan and clean Release. Leak detection was disabled. |
| Independent checks | 1,200 scheduling comparisons and 300 paging runs covering 19,200 access rows passed in Debug, Release and clean Release. |
| Frontend regression | Production build and Playwright checks at 1440, 1024, 390 and 320 pixels passed. The frontend was unchanged. |

## Current capabilities

The [native debugger](TIME_TRAVEL_DEBUGGER.md) captures a complete
[resume image](SNAPSHOT_DESIGN.md) of the built-in simulation. It restores
pending work, process and CPU state, address spaces, frames, TLB lines,
replacement progress, counters and history. The [replay model](REPLAY_MODEL.md)
supports single-event undo and redo, timestamp and sequence searches,
manual and periodic checkpoints, history filters, typed comparisons
and independent branches.

The demo restored event position 42 at tick 3, reversed a dirty eviction
and reproduced the original 117-event history after 95 replayed dispatches.
The original ended at tick 17. Adding a three-tick job produced a separate
134-event run ending at tick 23. See the [benchmark results](BENCHMARKS.md)
for checkpoint intervals of 10, 50 and 100 events.

```bash
cmake -S . -B build-Release -DCMAKE_BUILD_TYPE=Release -DKERNELX_BUILD_BENCHMARKS=ON
cmake --build build-Release --parallel 4
ctest --test-dir build-Release --output-on-failure
./build-Release/engine/kernelx_debugger_demo
./build-Release/engine/kernelx_debugger_benchmark
```

Previous milestones remain available through the [process manager](PROCESS_MANAGEMENT.md),
[six scheduling policies](CPU_SCHEDULING.md), [virtual memory](MEMORY_MANAGEMENT.md)
and [TLB and page replacement](PAGING_PERFORMANCE.md).

## Limits

- Snapshots are in memory and cover built-in ProcessManager scenarios.
  External selectors, arbitrary callbacks and failed or active dispatches
  cannot be checkpointed. Start the controller before the first dispatch.
- Checkpoints retain pending queues and active state by value. History
  grows with execution. A branch copies the recorded row prefix. There
  is no archival file format or automatic retention limit.
- Optimal requires a predefined trace. The memory model stores metadata
  without program bytes. Dirty write-backs consume zero virtual ticks.
- LeakSanitizer remains unverified. The browser bridge, interactive
  visualization, CI and deployment remain open.

## Day 8 handoff

Day 8 targets frontend visualization. The proposed integration work is to

1. Expose the debugger through a typed browser adapter, preserving 64-bit
   IDs and ticks. Start with the [proposed interface](docs/ENGINE_INTERFACE.md).
2. Bind timeline navigation, playback, checkpoints and branch selection
   to native commands. Identify same-tick events by execution position.
3. Synchronize process and ready-queue views, CPU and Gantt history,
   memory mappings, TLB activity, page faults and state comparisons.
4. Validate the displayed states against the five native experiments,
   including undo at position 43 and restoration of the original branch.

No Day 8 implementation has started. The next daily brief sets the final
scope. See the [test guide](TESTING.md) and [daily log](DAILY_LOG.md).
