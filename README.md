# OS_Simulator

## KERNELX · Inside the Operating System

An interactive operating system laboratory built around a deterministic C++20 simulator.
The simulator models OS decisions in virtual time. It does not execute processes on your host.

[Repository](https://github.com/Maddy2437/OS_Simulator) · [Milestone status](PROJECT_STATUS.md) · [Architecture](ARCHITECTURE.md) · [Test guide](TESTING.md)

### What works on Day 1

- **Native core** — an integer virtual clock, two typed event payloads, deterministic ordering, single-event stepping, run-to-empty, history and reset.
- **Dashboard** — a responsive overview, setup guide, navigable module previews and an empty event log. The browser explicitly shows the engine as disconnected.
- **Tests** — GoogleTest coverage for the native API and an optional Playwright smoke test for the production dashboard.

The goal is to let students follow why an OS makes a decision and engineers inspect the C++ behind it. Process control blocks, six CPU policies, paging, TLB and replacement algorithms, time travel, WebAssembly, benchmarks and public deployment are planned. No API key or application server is required.

### Try the native demo

Use a C++20 compiler, CMake 3.24 or later and a build tool such as Make. These commands target a single-configuration Linux or macOS build. On Windows, WSL with these tools can use the same commands. GoogleTest 1.12+ is detected by CMake config, or CMake fetches a pinned 1.15.2 archive on first configuration.

```bash
git clone https://github.com/Maddy2437/OS_Simulator.git
cd OS_Simulator
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
./build/engine/kernelx_demo
```

The demo schedules three events, drains the queue and prints the resulting history.

```text
t=0 #1 ProcessArrival(P1)
t=2 #2 ProcessArrival(P2)
t=5 #3 TimerInterrupt
```

The first field is virtual time. The second is the insertion ID. Try changing the arrival at tick 2 to tick 5 in [the demo](engine/src/demo.cpp) and rebuilding. It will precede the timer because it was scheduled first. No real processes are created.

### Open the dashboard

With Node.js 22.12+ or Node 24 and npm, run from the repository root.

```bash
cd frontend
npm ci
npm run dev
```

Open the local URL printed by Vite. To check the TypeScript types and produce a static bundle, run `npm run build` inside `frontend/`. Use `npm run preview` to serve the build. The dashboard uses React, TypeScript, Vite, Tailwind CSS, Zustand, Lucide icons, local fonts and SVG. Opening it will not launch the native demo.

### Engineering notes

- [Simulation model](SIMULATION_MODEL.md) covers time, ordering, complexity and error behavior.
- [Design decisions](DESIGN_DECISIONS.md) explains the trade-offs.
- [Browser interface](docs/ENGINE_INTERFACE.md) describes the proposed service boundary.
- [Daily log](DAILY_LOG.md) records checks and handoff details.
- [License](LICENSE) records the current rights notice.
