# KERNELX project status

**Day 4 of 10 · 14 December 2026 · CPU scheduling and comparison**

| Item | Verified result |
| --- | --- |
| Repository | [Maddy2437/OS_Simulator](https://github.com/Maddy2437/OS_Simulator), public, branch `main` |
| Latest code, tests and benchmarks | [fc48363debd1108b7d26f7aa61baaedb098da665](https://github.com/Maddy2437/OS_Simulator/commit/fc48363debd1108b7d26f7aa61baaedb098da665) |
| Verified main before status and log update | [1b00a3e63b4676768ca17fc5171f2ead93a24a60](https://github.com/Maddy2437/OS_Simulator/commit/1b00a3e63b4676768ca17fc5171f2ead93a24a60) |
| Current main | [Commit history](https://github.com/Maddy2437/OS_Simulator/commits/main/) or `git rev-parse origin/main` after fetching |
| Native | C++20 Debug, Release and tests-off builds passed. Both earlier demos matched the baseline. |
| Verification | 111/111 GoogleTests passed in Debug, Release, a clean Release export from GitHub and ASan/UBSan. Leak detection disabled. All 1,200 independent CLI checks passed in both native modes. |
| Browser | TypeScript and Vite production build passed. Chromium smoke checks passed at 1440, 1024, 390 and 320 pixels. |
| Benchmark | [Measured scheduling runs](BENCHMARKS.md) at 100 and 1,000 jobs for each policy |

## Current capabilities

The [scheduling CLI](CPU_SCHEDULING.md) supports custom jobs and scenarios
A–F. Run FCFS, SJF, SRTF, Round Robin, priority or preemptive priority.
Configure the quantum and switch cost. Inspect actual execution, idle and
switch intervals, policy decisions and [metrics](SCHEDULING_METRICS.md).
Comparison reruns identical jobs with isolated initial state.

```bash
cmake -S . -B build-Release -DCMAKE_BUILD_TYPE=Release
cmake --build build-Release --parallel 4
ctest --test-dir build-Release --output-on-failure
./build-Release/engine/kernelx_schedule --scenario A --compare --switch 1
./build-Release/engine/kernelx_schedule --scenario D --algorithm srtf
```

The [process manager](PROCESS_MANAGEMENT.md) retains the original single
kernel, process table, ready queue and CPU. Existing simulated calls,
preemption, I/O, cancellation and lifecycle controls remain available.
See [architecture](ARCHITECTURE.md), [event ordering](SIMULATION_MODEL.md),
[test coverage](TESTING.md) and the [daily log](DAILY_LOG.md).

## Constraints and pending work

- Single CPU, known burst lengths and one planned I/O point per image.
  Lower priority numbers win. Static priority has no aging and can starve jobs.
- Ranked policies scan the existing queue. Cancellation is linear in pending
  events. Batch runs keep full histories and default to one million events per
  policy. The C++ configuration can change this bound.
- Browser scheduling visualization, WebAssembly, time travel, CI and
  deployment are pending. Scheduling currently runs through the C++ API and CLI.
- Leak checking remains unverified on this host.

## Day 5 handoff

The next milestone is virtual memory. Page tables, frames, address translation
and page faults remain unimplemented. Wait for the Day 5 brief before changing
the model. Begin with a clean checkout, fetch the current main branch and
rerun the [baseline checks](TESTING.md). Preserve the kernel's single time
source and the scheduler's CPU accounting.
