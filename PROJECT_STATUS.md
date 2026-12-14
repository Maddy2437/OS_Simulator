# KERNELX project status

**Day 3 of 10 · 14 December 2026 · Native process management implemented and verified**

| Item | Verified result |
| --- | --- |
| Repository | [Maddy2437/OS_Simulator](https://github.com/Maddy2437/OS_Simulator), public, default branch `main` |
| Latest tested implementation | [e94c476623110221a1424ca79ef62efadd5cc2a6](https://github.com/Maddy2437/OS_Simulator/commit/e94c476623110221a1424ca79ef62efadd5cc2a6) |
| Latest verified commit before this handoff | [f35a9798505cded3a708fd1c43aac95df1b16e61](https://github.com/Maddy2437/OS_Simulator/commit/f35a9798505cded3a708fd1c43aac95df1b16e61) |
| Tip including handoff | [Latest main commit](https://github.com/Maddy2437/OS_Simulator/commits/main/) or `git rev-parse origin/main` after fetching |
| Native builds | Debug, Release and a clean source export of the published implementation succeeded. The original kernel demo and new process demo matched across builds. |
| Verification | 77/77 tests in Debug, Release, clean Release and an ASan/UBSan run with leak detection disabled. The original 40 tests also passed separately. |
| Browser | Existing TypeScript/Vite production build and all four Chromium viewport checks passed. Browser integration is still pending. |
| Performance | Paired median at 1,000,000 preloaded timers was 368.893 ms for Day 3 versus 249.946 ms for Day 2. See [benchmark details](BENCHMARKS.md). |

## Current capabilities

The [process manager](PROCESS_MANAGEMENT.md) drives a single Day 2 engine with
one heap and virtual clock. It owns noncopyable PCBs, the ready queue, CPU
reservations and execution history. Selection defaults to the front of the
ready queue. The engine supports preemption, timed I/O, context-switch delay
and cancellation, simulated fork, exec, wait and exit, and administrative
termination. Process transitions and execution outcomes are inspectable.

The native process demo completes 36 events at tick 18. P1, P2 and P3 use
15 CPU ticks in total. Three switches cost one tick each. Twelve repeat runs
produced identical PCBs, event records, slices and final state. See the
[architecture](ARCHITECTURE.md), [simulation model](SIMULATION_MODEL.md),
[test guide](TESTING.md) and [daily log](DAILY_LOG.md).

## Limitations

- One CPU, FIFO selection, one planned I/O point per program and explicit
  blocking commands. No real system calls, memory pages or device contention.
- Cancellation and ready membership checks are linear. History and completed
  PCBs stay resident until reset. The timer benchmark showed a throughput
  regression. The original kernel's correctness checks still pass.
- Leak detection remains unverified in this environment. No unresolved build
  or test failure is known.
- Scheduling algorithms, virtual memory, time travel, WebAssembly, browser
  integration, CI and production deployment remain pending.

## Day 4 handoff

Wait for a separate prompt. Read this file and the latest log entry. Check
`git status --short --branch`, `git fetch origin main` and `git log -1 origin/main`
before editing. Resolve any divergence and rerun the baseline.

The next milestone is CPU scheduling. Implement FCFS, non-preemptive SJF,
SRTF, Round Robin, non-preemptive priority and preemptive priority. Reuse the
selection boundary, CPU slices and switch-cost model. Add scheduling metrics,
Gantt data, policy comparison, explanations of decisions, tie cases and tests.
Verify builds, update the handoff and publish to the same repository.
