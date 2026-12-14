# KERNELX project status

**Day 2 of 10 · 14 December 2026 · Discrete-event kernel implemented and verified**

| Item | Verified result |
| --- | --- |
| Repository | [Maddy2437/OS_Simulator](https://github.com/Maddy2437/OS_Simulator), public, default branch `main` |
| Latest kernel and benchmark commit | [804760de81718196eb2076dd547c1a82b4e65549](https://github.com/Maddy2437/OS_Simulator/commit/804760de81718196eb2076dd547c1a82b4e65549) |
| Last verified main tip before this handoff | [297ebb7cd3ff055d839738b8c6dac5ca4127ceed](https://github.com/Maddy2437/OS_Simulator/commit/297ebb7cd3ff055d839738b8c6dac5ca4127ceed) |
| Current tip including this report | [Latest main commit](https://github.com/Maddy2437/OS_Simulator/commits/main/) or `git rev-parse origin/main` after fetching |
| Builds | Native Debug and Release, tests-off Release and clean Release source export passed. TypeScript and Vite production build passed. |
| Verification | 40/40 GoogleTest cases per configuration. All 40 also passed with ASan and UBSan, with leak checking disabled. Four Chromium viewport checks passed. |
| Performance | At 1,000,000 preloaded timers, 295.778 ms median engine run and 3,380,911 events/s. See [measurements](BENCHMARKS.md). |

## Current capabilities

The C++20 kernel owns a monotonic clock, stable event heap, typed dispatcher and
structured logger. It exposes a read-only state summary, step, bounded and full
runs, cooperative pause, resume and reset. Callbacks can generate work at the
current or a later tick. Exceptions leave the engine Failed until reset. The
[demo](engine/src/demo.cpp) pauses at tick 5 and processes a timer and I/O
completion at tick 8. See the [simulation model](SIMULATION_MODEL.md),
[architecture](ARCHITECTURE.md), [test guide](TESTING.md) and [daily log](DAILY_LOG.md).

## Limitations

- Execution is synchronous and single-threaded. Use a finite event budget for
  workloads that may keep scheduling themselves. History grows with event count.
- Reset retains callback configuration and captured data. External effects of
  handlers cannot be rolled back. No state restoration is implemented.
- LeakSanitizer could not run in the current environment. No native test or
  production build failure remains unresolved.
- Process IDs are event metadata only. Process management, scheduling policies,
  virtual memory, time travel, WASM integration, CI and deployment are pending.
  The React shell explicitly reports a disconnected engine.

## Day 3 handoff

Wait for the Day 3 prompt. Start by reading this file and the latest daily log,
then check `git status --short --branch`, `git fetch origin main` and
`git log -1 origin/main`. Resolve any divergence before editing.

The planned milestone is process management. Introduce PCBs and a process table,
creation and termination, legal lifecycle transitions, blocking and unblocking,
dispatch and preemption support, simulated fork, exec, wait and exit, and a
context-switch model. Add transition and integration tests, rerun the build
and update the log before publishing. Full scheduling policies belong to Day 4.
