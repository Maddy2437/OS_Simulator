# KERNELX · final engineering handoff

**COMPLETE WITH DOCUMENTED LIMITATIONS** · 15 December 2026

[Run KERNELX](https://maddy2437.github.io/OS_Simulator/) · [Source](https://github.com/Maddy2437/OS_Simulator) · [Corrected prerelease](https://github.com/Maddy2437/OS_Simulator/releases/tag/v0.9.0-rc.2) · [Project report](FINAL_PROJECT_REPORT.md)

KERNELX lets a student follow a CPU decision through a process transition, a page fault and the resulting execution history. One can then restore the state immediately before that decision and replay it. The single-tab Chromium application and the Linux engine passed the checks below. No unresolved P0 or critical P1 was identified within that tested scope. Browser coverage and session lifetime limit the claim.

## Implementation inventory

Complete refers to the behavior described in the row. Native tests are under [engine/tests](../engine/tests). Browser evidence comes from [smoke](../frontend/tests/smoke.py), [acceptance](../frontend/tests/acceptance.py), [view tests](../frontend/tests/views.test.tsx) and the [real service tests](../frontend/tests/service.test.ts). The UI files are in [pages](../frontend/src/pages).

| Feature | Source implementation | Test evidence | UI integration | Final status |
|---|---|---|---|---|
| Discrete-event kernel | [SimulationEngine](../engine/src/core/SimulationEngine.cpp) and [events](../engine/src/events) | kernel_tests, cancellation_tests, all 117 event positions checked | Clock, step and ordered event list | Complete |
| Process management | [ProcessManager](../engine/src/process/ProcessManager.cpp) | process_manager_tests, system_tests, P1 I/O at 2–6 | PCB rows and debugger queues | Complete |
| CPU scheduling | [Scheduler and policies](../engine/src/scheduler) | Six policies, 1,200 matched schedules, redirected dispatch regression | Policy editor, Gantt, per-job and aggregate results | Complete |
| Virtual memory | [Memory manager and translator](../engine/src/memory) | memory_translation_tests and same VA yielding 42 and 298 | Page table, frame picker and isolated probe | Complete |
| TLB | [Tlb](../engine/src/memory/Tlb.cpp) | tlb_tests, invalidation and restore at 42/43 | Tagged lines, hits, misses and removals | Complete |
| Page replacement | [PageReplacement](../engine/src/memory/PageReplacement.cpp) | 300 trace runs and six Belady tables | FIFO, LRU, offline Optimal, dirty write-back | Complete |
| Time-travel debugger | [Controller, replay and snapshots](../engine/src/debugger) | Every-boundary system test, seven preset replays, same-tick diff | Seek, checkpoint, restore, replay and job fork | Complete |
| WASM integration | [Embind sessions](../bindings/wasm) and [worker service](../frontend/src/services) | Real binary in Node and Chromium, blocked load recovery | All six views consume native projections | Complete |
| Dashboard | Overview.tsx | Smoke, scale and startup at event 267 | Current CPU, workload and memory overview | Complete |
| Process Explorer | Processes.tsx | Acceptance and route reload | Selected PCB, states and lifecycle | Complete |
| Scheduling Lab | Scheduling.tsx and [Gantt](../frontend/src/components/Gantt.tsx) | Eleven rendered intervals and two rows checked, branch and switch regressions | Edit, apply, compare, zoom | Complete |
| Memory Explorer | Memory.tsx | Probe, denial, frame reuse and TLB assertions | Frames, page tables, cache and replacement | Complete |
| Event Inspector | Events.tsx | Six pages compared against a separate module invocation | Filtered write-back, detail and jump | Complete |
| Scenario Library | [Presets](../frontend/src/pages/scenarios.ts) and [Guide](../frontend/src/components/Guide.tsx) | Seven preset sessions, switching and mobile launch | Quick guide and scenario picker | Complete |
| Production deployment | [Static Pages branch](https://github.com/Maddy2437/OS_Simulator/tree/gh-pages) | [Hosted public journey](PRODUCTION_VERIFICATION.md) | Live modules, hash routes and refresh | Complete |
| Native feature parity | [Interface](ENGINE_INTERFACE.md) | Tested only exposed commands | One I/O wait per job, no arbitrary native process or mapping operations | Partial |
| Session persistence and disk I/O | [Model](SIMULATION_MODEL.md) | Reload starts a fresh session | No saved machine or backing disk | Missing |
| Other browsers and sustained use | [Scope](KNOWN_LIMITATIONS.md) | No Firefox, WebKit or soak result | Compatibility unknown | Unverified |

## Verified architecture

The [C++ engine](ENGINE_DESIGN.md) owns the event queue, virtual clock, process table, ready queue, scheduler and memory state. [Checkpoints](DEBUGGER_DESIGN.md) retain resumable state. Replay dispatches pending events with their original tie order. The [WASM adapter](WASM_INTEGRATION.md) exposes session operations to a worker. The [React workspace](FRONTEND_ARCHITECTURE.md) renders the confirmed state through a typed service and Zustand. No production simulation mock was found. The independent scheduling and paging models live in the test suite.

## Acceptance record

| Gate | Evidence and result |
|---|---|
| Fresh clone and README | Cloned the configured GitHub remote separately at rc.1 and again at the corrected source. Used the documented toolchain and tracked inputs. No generated files copied. [Commands and results](FINAL_VALIDATION_REPORT.md). |
| Native | CMake Release and 205/205 GoogleTests across 45 suites passed. Separate hosted Debug sanitizer checks passed. |
| WASM and frontend | Emscripten build, locked npm install, lint, TypeScript, 29/29 Vitest cases, production build and seven replay checks passed. The reconstructed screenshot set matched all 11 tracked images. |
| Integrated acceptance | [Eight steps](FINAL_END_TO_END_TEST.md) passed on a local production build and Pages. Time travel finished at tick 17, event 117. Checkpoint recovery reproduced the ordered events and CPU output. Reset then Round Robin finished at 72 without the old job or checkpoint. |
| Independent correctness | [Calculations and tests](FINAL_CORRECTNESS_AUDIT.md) cover 13/17 CPU utilization, four switches, address isolation, FIFO 9/10 faults, eviction, full snapshot equality and the three regressions. |
| Product | No broken route or dead primary control observed at the tested widths. Empty, loading, error and reconnect paths checked. Exhaustive control combinations, assistive technology and other browser engines remain unverified. |
| Resource use | [Measured rerun](FINAL_VALIDATION_REPORT.md) gave 3.33 million preloaded events/s, 23.159 ms for 1,000 RR jobs, 6.559 ms to restore the 100K-event snapshot at interval 50 and 350.3 ms for 8,436 events in Chromium. No sustained-memory claim. |
| Repository | GitHub rendered the README heading and dashboard. Relative Markdown paths, PNG files and common credential patterns checked. npm audit reported zero known vulnerabilities. [License](../LICENSE) reserves project rights. Generated deployment binaries belong on gh-pages and in release assets. |

## Delivery and revision identity

The starting tag [v0.9.0-rc.1](https://github.com/Maddy2437/OS_Simulator/releases/tag/v0.9.0-rc.1) points to f77afb7. Its downloaded checksum passed. It remains available. The latest application and test commit is [6982f66455366e828679fc0de114d0c1ef5230e2](https://github.com/Maddy2437/OS_Simulator/commit/6982f66455366e828679fc0de114d0c1ef5230e2). [CI on that commit](https://github.com/Maddy2437/OS_Simulator/actions/runs/49571955749) validated the deployed code. [Pages revision 6db971a](PRODUCTION_VERIFICATION.md) is tracked separately from main.

The documentation commit containing this report is the target of [v0.9.0-rc.2](https://github.com/Maddy2437/OS_Simulator/tree/v0.9.0-rc.2). Resolve its exact SHA with the commands below. The [release job](https://github.com/Maddy2437/OS_Simulator/actions/workflows/qa.yml) requires validation and sanitizers, checks the tag target and compares the downloaded archive with the tested ZIP. The [release notes](RELEASE_NOTES.md) include checksum and offline serving instructions.

## Reproduce locally

Use the [tested Linux toolchain](DEVELOPMENT_SETUP.md) with Emscripten 4.0.20 active, Node 24, a C++20 compiler, CMake, Python, clang-format and Playwright Chromium.

```bash
git clone https://github.com/Maddy2437/OS_Simulator.git
cd OS_Simulator
git rev-parse 'v0.9.0-rc.2^{commit}'
git switch --detach v0.9.0-rc.2
bash scripts/ci.sh
python3 frontend/tests/site.py
cd frontend
npm run dev
```

Open the local URL in Chromium. Choose **Quick guide → Time travel**, finish, seek event 42 and save. Step to 43 to observe the first dirty eviction, restore and finish again. See [seven demos](DEMO_GUIDE.md) and [the user guide](USER_GUIDE.md).

The [remaining limits](KNOWN_LIMITATIONS.md) include one simulated core, abstract zero-tick fault service, offline Optimal, a 12-job editor and up to 100 timed references. A reload discards history. Full projections and long traces can consume substantial memory. The most useful further validation would be cross-browser replay, keyboard and screen-reader coverage and longer memory profiling.
