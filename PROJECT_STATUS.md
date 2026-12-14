# KERNELX project status

**Day 5 of 10 · 14 December 2026 · Virtual memory and paging**

| Item | Verified result |
| --- | --- |
| Repository | [Maddy2437/OS_Simulator](https://github.com/Maddy2437/OS_Simulator), public, branch `main` |
| Latest code and tests | [ba80c6eeb36c85ac9bf891666235870f2612e8e7](https://github.com/Maddy2437/OS_Simulator/commit/ba80c6eeb36c85ac9bf891666235870f2612e8e7) |
| Published implementation and technical guides | [6e19c1aaf2dd1a5e4ba0aa246a4d667d85bef7e9](https://github.com/Maddy2437/OS_Simulator/commit/6e19c1aaf2dd1a5e4ba0aa246a4d667d85bef7e9) |
| Current tip including handoff | [Main history](https://github.com/Maddy2437/OS_Simulator/commits/main/) or `git rev-parse origin/main` after fetching |
| Native | Debug, Release and tests-off builds passed. The kernel, process and scheduling demos retained their baseline outputs. |
| Tests | 143 passed, zero failed in Debug, Release, clean Release from GitHub and ASan/UBSan. The 32 memory tests add to 111 existing tests. Leak checking was disabled. |
| Scheduler | 1,200 independent CLI comparisons passed in each build. All six policies preserved timelines, metrics and decisions with memory events. |
| Browser | TypeScript and Vite production build and Chromium checks at 1440, 1024, 390 and 320 pixels passed. |

## Current capabilities

Every process owns a private virtual address space. The [memory module](MEMORY_MANAGEMENT.md)
supports configurable page geometry, sparse single-level page tables, frame
ownership and reuse, read/write/execute validation, faults, snapshots and
statistics. It uses the original clock, event queue and lifecycle transitions.
The [process manager](PROCESS_MANAGEMENT.md) handles fork, exec, wait, exit
and termination. The [scheduler](CPU_SCHEDULING.md) retains all six policies
and their [performance metrics](SCHEDULING_METRICS.md).

```bash
cmake -S . -B build-Release -DCMAKE_BUILD_TYPE=Release
cmake --build build-Release --parallel 4
ctest --test-dir build-Release --output-on-failure
./build-Release/engine/kernelx_memory_demo
./build-Release/engine/kernelx_tests --gtest_filter='Memory*.*'
```

The demo translates VA 554 to PA 1322 for P1 and PA 42 for P2. It checks
unmapped and protected pages, fills all 64 frames and frees 63 on P1's
termination. At tick 10 all frames are free. See [architecture](ARCHITECTURE.md),
[event ordering](SIMULATION_MODEL.md), [tests](TESTING.md) and the
[daily log](DAILY_LOG.md).

## Known limits

- The simulator tracks mappings and metadata without storing program bytes.
  Accesses cost zero ticks. A fault returns a reason to the caller, who can
  explicitly map and retry. There is no automatic paging from disk.
- Fork creates an empty private table with the same limit. No sharing or
  copy-on-write. The allocator reports exhaustion without evicting a resident.
- Detailed history consumes storage proportional to activity until reset.
  One CPU, static priorities, known bursts and one planned I/O point per
  image remain the scheduling model.
- LeakSanitizer was unavailable for verification. WebAssembly, browser
  integration, time travel, CI and deployment are still pending.

## Day 6 handoff

The next brief covers the TLB and page replacement. Neither is implemented.
Start from a verified main checkout and rerun the [test guide](TESTING.md).

1. Integrate translation caching with process identity, permission checks
   and invalidation on mapping, protection and lifecycle changes.
2. Introduce deterministic victim selection when an allocation cannot obtain
   a free frame. Maintain correct forward and reverse mappings and access bits.
3. Trace hits, misses and evictions in the existing kernel. Compare policies
   on reproducible workloads and verify exact counts, isolation and replay.

Wait for the Day 6 brief to choose policies, capacities and timing conventions.
