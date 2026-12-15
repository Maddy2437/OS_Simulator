# KERNELX project status

**Day 8 of 10 · 15 December 2026 · Interactive browser simulator**

The [existing repository](https://github.com/Maddy2437/OS_Simulator) now
runs the C++20 engine in a WebAssembly worker. The [user guide](docs/USER_GUIDE.md)
walks through all six views, seven scenarios and a reproducible rewind exercise.

| Verification | Result |
| --- | --- |
| Day 7 baseline | Clean `main` at `a22c504`. All 200 tests passed in Debug and Release before integration. |
| Browser code on main | [5f87b98](https://github.com/Maddy2437/OS_Simulator/commit/5f87b9887f32107d993e61706b0a4296203c9db7). Fetched tree `7ee67c922df247de703f2dbac1f86c8bad9b6878` matches the clean build. |
| Technical guides on main | [ee211e2](https://github.com/Maddy2437/OS_Simulator/commit/ee211e2f7bee6f3cac8a2af1fcdcdfe21b1cbc9e). The final status and log revision is available in [main history](https://github.com/Maddy2437/OS_Simulator/commits/main/). |
| Native builds | Debug, Release, tests-off Release, ASan/UBSan and clean Release passed. Leak checking was disabled. |
| Regression suite | 200/200 GoogleTests in 44 suites, 1,200 schedule checks and 300 paging runs covering 19,200 reference rows |
| Browser build | Emscripten 4.0.20, TypeScript and Vite production build passed. The clean export produced identical static files. |
| Frontend tests | 11/11 real-module service tests and 10/10 React tests passed |
| Playwright | Four complete Chromium viewport runs and the missing-binary check passed |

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

## Day 9 readiness

The Day 8 application is buildable and ready for the next brief. Day 9 has
not started. No deployment was performed. Sessions remain in memory, the
browser uses bounded inputs and Chromium is the verified browser. See
[known limitations](docs/KNOWN_LIMITATIONS.md) and the [daily log](DAILY_LOG.md).
