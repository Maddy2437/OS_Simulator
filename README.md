# <img src="frontend/src/mark.svg" width="36" alt=""> KERNELX

**Inside the Operating System**

A deterministic, interactive operating-system simulator for exploring processes, CPU scheduling, virtual memory, TLB behavior, page replacement and time-travel debugging.

[**Launch KERNELX**](https://maddy2437.github.io/OS_Simulator/) · [Seven demos](docs/DEMO_GUIDE.md) · [Architecture](docs/ARCHITECTURE.md) · [Validation](docs/FINAL_VALIDATION_REPORT.md) · [Final handoff](docs/KERNELX_FINAL_HANDOFF.md) · [Release archive](https://github.com/Maddy2437/OS_Simulator/releases/tag/v0.9.0-rc.2)

[![KernelX validation](https://github.com/Maddy2437/OS_Simulator/actions/workflows/qa.yml/badge.svg?branch=main)](https://github.com/Maddy2437/OS_Simulator/actions/workflows/qa.yml)

![Mixed workload at tick 24 with P2 running, P5 blocked and 17 occupied frames](docs/assets/screenshots/dashboard.png)

## Overview

KERNELX runs a single simulated CPU inside a WebAssembly worker. The C++20 engine makes each decision. The React workspace shows how that decision affects the ready queue, Gantt timeline, page tables and event history. No account, API key or backend is required.

**Try a rewind in under a minute.** Open **Quick guide → Time travel**, run to completion, then open **Debugger** and seek tick 3. Step forward from event 42 to 43. The write-back count rises from zero to one. Step back and inspect the restored dirty page in **Memory Explorer**.

## Why KERNELX?

A scheduling average can hide a long first wait. A cache miss can still reach a resident page. A single virtual tick can contain multiple dispatches. KERNELX lets you isolate each case, follow the events that produced it and try a different input on a separate branch.

## Core features

| Experiment | What to inspect |
|---|---|
| [Processes](PROCESS_MANAGEMENT.md) | Admission, dispatch, I/O, termination and PCB transitions. Native APIs also support fork, exec and wait. |
| [Scheduling](CPU_SCHEDULING.md) | FCFS, SJF, SRTF, Round Robin, priority and preemptive priority. Compare six runs with identical jobs. |
| [Paging](MEMORY_MANAGEMENT.md) | Private virtual address spaces, frame ownership, permissions and translation probes. |
| [TLB and replacement](PAGING_PERFORMANCE.md) | Process-tagged LRU translation cache, FIFO, LRU, offline Optimal, dirty evictions and Belady’s anomaly. |
| [Time travel](docs/DEBUGGER_DESIGN.md) | Step, seek, restore, diff and fork a job from a recorded event boundary. |

## Architecture overview

```mermaid
flowchart TD
  UI["React views"] <--> Store["Zustand workspace"]
  UI -->|"inspection"| S["Typed service"]
  Store <--> S
  S <-->|"request ID and values"| W["Worker and Embind session"]
  W <--> D["C++ debugger and checkpoints"]
  D <--> E["Processes and event kernel"]
  E --> CPU["Scheduling and metrics"]
  E --> VM["Virtual memory and TLB"]
```

See [system boundaries](docs/ARCHITECTURE.md), [event ordering](docs/SIMULATION_MODEL.md) and [the browser contract](docs/ENGINE_INTERFACE.md).

## Technology stack

C++20, CMake and GoogleTest · Emscripten, WebAssembly and Embind · TypeScript, React, Zustand and Vite · Vitest, Testing Library and Playwright.

## Screenshots

![Round Robin timeline showing switch intervals between different processes](docs/assets/screenshots/gantt-chart.png)

| Scheduling and metrics | Frames and translation | Historical debugging |
|---|---|---|
| [![Scheduling](docs/assets/screenshots/cpu-scheduling.png)](docs/assets/screenshots/cpu-scheduling.png) | [![Memory](docs/assets/screenshots/memory-explorer.png)](docs/assets/screenshots/memory-explorer.png) | [![Debugger](docs/assets/screenshots/time-travel-debugger.png)](docs/assets/screenshots/time-travel-debugger.png) |

[Processes](docs/assets/screenshots/process-explorer.png) · [Page table](docs/assets/screenshots/page-table.png) · [TLB](docs/assets/screenshots/tlb-inspector.png) · [Events](docs/assets/screenshots/event-inspector.png) · [Scenario library](docs/assets/screenshots/scenario-library.png) · [Mobile](docs/assets/screenshots/dashboard-mobile.png)

## Demo scenarios

Start with **Process lifecycle**, **Scheduling comparison** and **Round Robin** for CPU decisions. **Page faults** and **Page replacement** separate permissions from residency. **Time travel** and **Mixed workload** combine I/O, paging and replay. The [guide](docs/DEMO_GUIDE.md) gives exact results and the [runner](scenarios/verify.mjs) checks them using the built module.

## Getting started

[Open the live application](https://maddy2437.github.io/OS_Simulator/) in Chromium. For local development install the [verified toolchain](docs/DEVELOPMENT_SETUP.md) and activate Emscripten 4.0.20 with Node 24.

```bash
git clone https://github.com/Maddy2437/OS_Simulator.git
cd OS_Simulator/frontend
npm ci
npm run dev
```

## Build instructions

From the repository root with a C++20 compiler and CMake 3.24 or newer, run

```bash
cmake -S . -B build-ci -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DKERNELX_BUILD_BENCHMARKS=ON
cmake --build build-ci --parallel 4
build-ci/engine/kernelx_debugger_demo
(cd frontend && npm ci && npm run build)
```

The production build includes its WASM module. Serve `frontend/dist` over HTTP. See [deployment](docs/DEPLOYMENT.md).

## Running tests

```bash
ctest --test-dir build-ci --output-on-failure --no-tests=error
(cd frontend && npm run lint && npm run typecheck && npm test)
node scenarios/verify.mjs
python3 frontend/tests/smoke.py
python3 frontend/tests/site.py
python3 frontend/tests/acceptance.py
```

Install the [Python and Chromium prerequisites](docs/DEVELOPMENT_SETUP.md) first. Run `bash scripts/ci.sh` for the suite including independent scheduling and paging oracles, benchmarks and scale checks. [Final results](docs/FINAL_VALIDATION_REPORT.md) cover 205 native cases, 29 frontend tests and seven replayed presets.

## WASM integration

Emscripten builds an ES module and a WASM binary. One module worker owns the native session. The typed service merges history deltas and sends confirmed state to the UI. [Build and ownership](docs/WASM_INTEGRATION.md) · [Frontend architecture](docs/FRONTEND_ARCHITECTURE.md)

## Project structure

| Directory | Contents |
|---|---|
| [engine](engine) | Kernel, processes, scheduling, memory, debugger, native tests, CLIs and benchmarks |
| [bindings/wasm](bindings/wasm) | Session command handling and view projection |
| [frontend](frontend) | React views, workspace, worker, assets and browser tests |
| [scenarios](scenarios) | Verification runner using the UI's input definitions |
| [scripts](scripts) and [workflows](.github/workflows) | Reproducible validation and release checks |
| [docs](docs) | Design, experiments, QA evidence, screenshots and reports |

## Technical design decisions

The event heap orders equal ticks by insertion ID. TLB keys include process identity. Snapshots preserve pending work and ordering counters, then replay checks actual dispatch results against the recorded branch. [Trade-offs and complexity](docs/TECHNICAL_DECISIONS.md) · [Engine diagrams](docs/ENGINE_DESIGN.md)

## Performance benchmarks

The [Day 9 measurements](docs/PERFORMANCE_BENCHMARKS.md) recorded 277.343 ms to drain one million preloaded native events. The [fresh-clone check](docs/FINAL_VALIDATION_REPORT.md) recorded 350.3 ms for a 12-job, 8,436-event Chromium run. These exercise different workloads and are machine-specific.

## Known limitations

Single CPU, bounded editor, one planned I/O wait per browser job, abstract write-backs and fixed-trace Optimal. Reset and reload discard session history. Dense traces can slow projection and rendering. Browser verification covers Chromium. [Detailed limits](docs/KNOWN_LIMITATIONS.md)

## Roadmap

Validate Firefox and WebKit, audit keyboard and assistive technology support, measure longer sessions and reduce full-history copying before increasing editor limits. Evaluate a versioned scenario export separately.

## Contributing

See [contribution guidance](CONTRIBUTING.md) for reproducible reports, tests and permission requirements.

## License

[Copyright © 2026 Madhav Soni. All rights reserved.](LICENSE) No additional project license has been granted. The static build includes [third-party notices](https://maddy2437.github.io/OS_Simulator/NOTICE.txt).
