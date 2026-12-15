# KERNELX project status

**Day 9 of 10 · 15 December 2026 · Release stabilization**

**Conditionally ready** for the documented Chromium demonstration.
[Decision and pending Day 10 checklist](docs/RELEASE_READINESS.md) ·
[Health audit](docs/PROJECT_HEALTH_AUDIT.md) · [QA report](docs/QA_REPORT.md)

| Verification | Result |
| --- | --- |
| Day 8 baseline | Clean main at 35d0e06. 200 native and 21 frontend cases passed. |
| Candidate code | [d30459a](https://github.com/Maddy2437/OS_Simulator/commit/d30459ad71db12734c593b28c48908e462e26494) fixes two scheduling boundaries, malformed loads and stale inspection replies. |
| Native | 205/205 in 45 suites in Debug, clean Release and ASan/UBSan. Hosted leak-enabled job passed. |
| Independent checks | 1,200 schedule runs and 300 paging runs with 19,200 rows matched. |
| Browser | 26/26 Vitest cases. Strict TS, lint, production build, four viewports, reset and reload, blocked binary and large trace passed. |
| Stress | 1M kernel events, 101K scheduler events, 100K debugger events and 8,436 browser events. [Measurements](docs/PERFORMANCE_BENCHMARKS.md) |
| CI | [Hosted validation](https://github.com/Maddy2437/OS_Simulator/actions/runs/49453423838) and [sanitizer job](https://github.com/Maddy2437/OS_Simulator/actions/runs/49453859307/job/152233798606) passed. Check [main](https://github.com/Maddy2437/OS_Simulator/commits/main/) for the final documentation revision. |

## Run locally

Activate [Emscripten and Node.js](docs/WASM_INTEGRATION.md), then run

```bash
cd frontend
npm ci
npm run dev
```

`npm test` runs Vitest and `npm run build` produces the production files.
See [browser validation](docs/FRONTEND_TESTING.md) and [native validation](TESTING.md).

## Implemented and verified

- [React and Zustand](docs/FRONTEND_ARCHITECTURE.md) share a single live
  engine projection across the dashboard, process, CPU, memory, event and
  debugger views. The [worker contract](docs/ENGINE_INTERFACE.md) exposes
  detached state, incremental history and structured errors.
- The workload editor configures jobs, I/O, priorities, all six scheduling
  policies, switching cost, quantum, frames, TLB and reference traces.
  Scheduling metrics, Gantt intervals and explanations come from C++.
- Memory inspection covers frame ownership, page tables, access rights,
  translation probes, TLB entries and replacement decisions. The independent
  Belady experiment reproduces 9 and 10 FIFO faults with 3 and 4 frames.
- The browser restores and replays the [native debugger](TIME_TRAVEL_DEBUGGER.md)
  experiment through 117 events and tick 17. The additional-job branch
  reaches 134 events and tick 23. Returning to main preserves its history.

## Next milestone

Day 10 remains pending. No deployment or release tag has been made.
Use the [release checklist](docs/RELEASE_READINESS.md), [known limitations](docs/KNOWN_LIMITATIONS.md)
and [daily log](DAILY_LOG.md) for the handoff.
