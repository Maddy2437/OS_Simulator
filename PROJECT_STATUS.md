# KERNELX project status

**Final acceptance · 15 December 2026 · COMPLETE WITH DOCUMENTED LIMITATIONS**

[Launch KERNELX](https://maddy2437.github.io/OS_Simulator/) · [Demo guide](docs/DEMO_GUIDE.md) · [Final handoff](docs/KERNELX_FINAL_HANDOFF.md) · [Validation](docs/FINAL_VALIDATION_REPORT.md)

The [Day 9 decision](docs/RELEASE_READINESS.md) remains conditional for a bounded Chromium demonstration. No known P0 or P1 remains in that scope. The candidate is **v0.9.0-rc.2**. The [publication workflow](https://github.com/Maddy2437/OS_Simulator/actions/workflows/qa.yml) checks the target commit before reporting success. See [GitHub releases](https://github.com/Maddy2437/OS_Simulator/releases) for the published tag and assets.

| Verification | Result |
|---|---|
| Starting point | Clean main at f77afb7 (rc.1). Two independent remote clones, including corrected code at 6982f66. |
| Native and oracles | 205/205 GoogleTests in 45 suites. Matched 1,200 schedules and 19,200 paging rows. |
| Browser | 29/29 Vitest cases. Production build, four viewports, seven preset replays and 8,436-event run passed. |
| Public site | [Deployment](https://github.com/Maddy2437/OS_Simulator/actions/runs/49571923537) and [live checks](https://github.com/Maddy2437/OS_Simulator/actions/runs/49571955749/job/152639602879) passed. |
| CI | [Validation and hosted sanitizer jobs](https://github.com/Maddy2437/OS_Simulator/actions/runs/49571955749) passed for 6982f66. Release publication verifies the tag and downloaded ZIP on the documentation commit. |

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

## Remaining work

Check additional browser engines, sustained memory use and assistive technology. Session data remains ephemeral. See [known limitations](docs/KNOWN_LIMITATIONS.md), [setup](docs/DEVELOPMENT_SETUP.md) and the [daily log](DAILY_LOG.md).
