# OS_Simulator

## KERNELX · Inside the Operating System

An interactive operating system laboratory built around a deterministic C++20 simulator.
The simulator models OS decisions in virtual time. It does not execute processes on your host.

[Repository](https://github.com/Maddy2437/OS_Simulator) · [Milestone status](PROJECT_STATUS.md) · [Architecture](ARCHITECTURE.md) · [Test guide](TESTING.md)

### What works on Day 7

- **[Time-travel debugger](TIME_TRAVEL_DEBUGGER.md)** — immutable checkpoints, forward and backward stepping, historical filtering, structured state comparisons and independent workload branches.
- **[Paging experiments](PAGING_PERFORMANCE.md)** — a process-tagged LRU TLB, demand faults, FIFO, LRU, offline Optimal, dirty write-backs and per-reference comparisons.
- **[Virtual memory](MEMORY_MANAGEMENT.md)** — per-process page tables, sparse physical frames, read/write/execute checks, page faults, cleanup and inspection.
- **[CPU scheduling](CPU_SCHEDULING.md)** — six native policies, custom jobs, I/O, adjustable quantum and switching cost, event-derived Gantt timelines, decision explanations and [performance metrics](SCHEDULING_METRICS.md).
- **Process management** — typed PIDs, inspectable PCBs, automatic admission, one CPU, FIFO selection, context-switch cost, preemption, I/O and simulated fork, exec, wait and exit.
- **Native kernel** — monotonic virtual time, typed callbacks, deterministic scheduling, step, bounded runs, pause, resume, reset and inspectable execution outcomes.
- **Dashboard** — responsive module previews and setup help. The browser remains disconnected from the native engine.
- **Verification** — 200 GoogleTest cases, 300 independent paging comparisons, 1,200 independent schedule checks, an optional Playwright smoke test and a [reproducible benchmark](BENCHMARKS.md) through one million events.

The goal is to let students follow OS decisions and engineers inspect the C++ behind them. WebAssembly, debugger visualization and deployment are planned. No API key or application server is required.

### Try the native demo

Use a C++20 compiler, CMake 3.24 or later and a build tool such as Make. These commands target a single-configuration Linux or macOS build. On Windows, WSL with these tools can use the same commands. GoogleTest 1.12+ is detected by CMake config, or CMake fetches a pinned 1.15.2 archive on first configuration.

```bash
git clone https://github.com/Maddy2437/OS_Simulator.git
cd OS_Simulator
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
./build/engine/kernelx_process_demo
./build/engine/kernelx_demo
```

### Rewind a dirty-page eviction

```bash
./build/engine/kernelx_debugger_demo
ctest --test-dir build -R '^(Snapshot|Debugger|ReplayIntegration)' --output-on-failure
```

The demo undoes event 43, restores the dirty page and pending work, then
reproduces the original 117-event run. It also forks the scenario and
compares two historical states. See the [API guide](TIME_TRAVEL_DEBUGGER.md),
[snapshot design](SNAPSHOT_DESIGN.md) and [replay model](REPLAY_MODEL.md).

### Compare page replacement

```bash
./build/engine/kernelx_paging --demo
./build/engine/kernelx_paging --belady
./build/engine/kernelx_paging --file engine/examples/isolation.trace --frames 2 --tlb 4
./build/engine/kernelx_paging --trace 1,2,1,3,1,2 --frames 2 --tlb 1 --policy lru
```

On the classic trace, FIFO faults rise from 9 to 10 when memory grows
from three to four frames. Check step 7 in the [execution tables](PAGING_PERFORMANCE.md)
to see how the load order causes the extra fault.

### Trace a virtual address

```bash
./build/engine/kernelx_memory_demo
./build/engine/kernelx_tests --gtest_filter='Memory*.*'
```

P1 and P2 both access byte 554. Their tables map VPN 2 to frames 5
and 0 respectively. With 256-byte pages, each translation keeps offset
42 and produces a different physical address, 1322 or 42. The demo then
checks fault reporting, exhausted frames and process cleanup. The
[model and example](MEMORY_MANAGEMENT.md) explain how to map a page
and retry a failed access. The simulator models addresses and access
metadata without a backing byte array.

### Compare CPU schedulers

```bash
./build/engine/kernelx_schedule --scenario A --compare
./build/engine/kernelx_schedule --scenario D --algorithm srtf
./build/engine/kernelx_schedule --algorithm rr --quantum 2 --switch 1 --process 0,6,1,2,3 --process 1,4,3
```

In scenario A with zero switch cost, SRTF has the lowest average wait
(3.5 ticks). With a one-tick cost, SJF wins on wait (5.5 ticks versus
6 for SRTF). Run the first command again with `--switch 1` to see how
preemption changes the trade-off. A single-policy run prints the timeline,
each process's metrics and the reasons for dispatches and interruptions.

### Follow the process demo

`kernelx_process_demo` prints 36 events, the CPU slices and the final process
table. P1 requests I/O at tick 2, returns to Ready at 5, then resumes at tick 14
with its program counter at 2. Three one-tick switches plus 15 ticks of CPU work
give a final time of 18. The following excerpt comes from the Release build.

```text
P1 [0,2)  PC 0 -> 2
P2 [3,7)  PC 0 -> 4
P3 [8,13)  PC 0 -> 5
P1 [14,18)  PC 2 -> 6

PID  Name  State       Arrival  CPU  Left  Wait  Finish  Turnaround
1    P1    Terminated  0        6    0     9     18      18
2    P2    Terminated  1        4    0     2     7       6
3    P3    Terminated  3        5    0     5     13      10
Completed at tick 18
```

See [Process management](PROCESS_MANAGEMENT.md) for the worked timeline and
[the example](engine/src/process_demo.cpp) for configuration. The dashboard
does not run this native code yet.

### Follow the original kernel demo

The demo schedules four events out of timestamp order. An arrival handler creates an I/O request and the request handler schedules a completion. The first timer requests a pause and the demo resumes.

```text
Paused at t=5 with 2 pending
1 t=0 #3 ProcessArrival(P1) [Handled]
2 t=2 #4 ProcessArrival(P2) [Handled]
3 t=3 #5 IoRequest(P1) [Handled]
4 t=5 #2 TimerInterrupt [Handled]
5 t=8 #1 TimerInterrupt [Handled]
6 t=8 #6 IoCompleted(P1) [Handled]
Completed at t=8 with 6 events and 1 I/O completion(s)
```

Compare the last two rows. The timer and completion are both due at tick 8. The timer was inserted first (ID 1), so it runs before the completion (ID 6). The first number on each row is the execution order. The ID after `#` is the insertion order. See [the scenario](engine/src/demo.cpp) and [scheduling rules](SIMULATION_MODEL.md).

### Run the benchmark

```bash
cmake -S . -B build-Release -DCMAKE_BUILD_TYPE=Release -DKERNELX_BUILD_BENCHMARKS=ON
cmake --build build-Release --target kernelx_benchmark kernelx_schedule_benchmark --parallel 4
./build-Release/engine/kernelx_benchmark
./build-Release/engine/kernelx_schedule_benchmark
./build-Release/engine/kernelx_debugger_benchmark
```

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
