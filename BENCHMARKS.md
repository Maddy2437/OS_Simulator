# Discrete-event kernel baseline

Measured 14 December 2026 on the native Release build at
[804760d](https://github.com/Maddy2437/OS_Simulator/commit/804760de81718196eb2076dd547c1a82b4e65549).
These are elapsed wall-clock measurements of a synthetic workload. Simulated
time is represented by integer ticks and is independent of these measurements.

## Reproduce

```bash
cmake -S . -B build-Release -DCMAKE_BUILD_TYPE=Release -DKERNELX_BUILD_BENCHMARKS=ON
cmake --build build-Release --target kernelx_benchmark --parallel 4
./build-Release/engine/kernelx_benchmark
```

The opt-in benchmark has no external framework dependency. Add `-DBUILD_TESTING=OFF`
when configuring a standalone build without GoogleTest. The executable writes CSV
and returns a nonzero exit code if validation fails.

## Results

Each time is the median of five measured passes after one warm-up at that size.
Each column is calculated independently. Run range shows the fastest and slowest
of the five engine runs. Throughput is event count divided by median run time.

| Events | Queue insert (ms) | Queue pop (ms) | Engine run (ms) | Run range (ms) | Events/s |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 1,000 | 0.023445 | 0.037366 | 0.042303 | 0.029224–0.065558 | 23,638,985 |
| 10,000 | 0.516274 | 0.874512 | 1.057256 | 0.980811–1.125129 | 9,458,447 |
| 100,000 | 4.343168 | 12.284845 | 14.096934 | 13.958706–16.449409 | 7,093,741 |
| 1,000,000 | 45.480355 | 261.618724 | 295.778271 | 260.214789–312.128013 | 3,380,911 |

For one million events, a preloaded engine took a median **295.78 ms** to drain
the queue. Queue retrieval alone was more expensive than insertion at every
size. The engine run already includes removal. Adding the pop and run columns
would count that work twice. These independent samples cannot isolate the
cost of logging by subtraction.

## Workload and measurement boundaries

- Linux x86-64, Debian 13. The environment reported an AMD EPYC 9V74 80-Core
  Processor model, nine available logical CPUs and 9.7 GiB of memory. The
  benchmark uses a single thread in a shared environment.
- GCC 14.2.0, CMake 3.31.6, C++20 with `-O3 -DNDEBUG`. Timed with
  `std::chrono::steady_clock`. No sanitizers, CPU pinning or frequency controls.
- For each N, seed `std::mt19937` with `0x4b58`. Each timer's timestamp is the
  next generator value modulo N/4. This creates out-of-order work and ties.
  Precompute an independent reference by stable-sorting IDs by timestamp.
- **Insert** times scheduling all N timers into a new standalone heap, including
  validation, sequence assignment, allocations and heap maintenance.
- **Pop** times draining that heap, including writing each returned ID to a
  preallocated vector. The complete ID vector must match the reference.
- **Run** times only `engine.run()` on a separate preloaded engine. It includes
  queue removal, clock advancement, dispatch to a counter callback, history
  growth, outcome recording and completion. Registration and preloading are
  excluded. Each sample uses fresh containers.
- Workload generation, reference sorting, post-run validation, output and
  destruction are outside the intervals. Every pass checks callback count,
  processed count, final status, time, pending count and each record's sequence,
  timestamp, order and outcome.

Small runs are sensitive to clock and scheduling noise. The observed rate
decreases as the heap grows. These numbers do not predict browser or WASM
performance, process scheduling workloads, handler-generated events or memory use.

## Day 3 regression check

The original numbers above remain the historical Day 2 baseline. On 14 December
2026 the same benchmark was rerun back-to-back using the Day 2 Release binary
and the final Day 3 Release build on the same host. The source of the benchmark
was unchanged. Each entry is the median of five preloaded engine runs after one
warm-up. These are timer events with a counter callback, not full process workloads.

| Events | Day 2 run (ms) | Day 3 run (ms) | Day 3 events/s |
| ---: | ---: | ---: | ---: |
| 1,000 | 0.036605 | 0.066070 | 15,135,462 |
| 10,000 | 1.105599 | 1.203586 | 8,308,505 |
| 100,000 | 13.291273 | 15.190131 | 6,583,222 |
| 1,000,000 | 249.945758 | 368.892721 | 2,710,815 |

At one million timers, the Day 3 median elapsed time was about 48% higher.
The paired ranges were 245.845–294.702 ms for Day 2 and 336.453–431.636 ms
for Day 3. All correctness checks passed. The shared host showed run-to-run
variation, so use the paired results as an observation rather than a fixed cost.

The initial Day 3 payload layout raised `sizeof(SimulationEvent)` from 24 to 40
bytes on this compiler. Encoding an absent secondary PID as zero internally
reduced it to 32 bytes while keeping the optional public accessor. Larger values
can cost more to move through the heap and history, but these measurements do
not isolate that effect. The benchmark never cancels work. Further profiling
should separate heap and logging costs before changing the data structures.

## Day 4 CPU scheduling

Build the optional [scheduling benchmark](engine/benchmarks/scheduling_benchmark.cpp)
from the repository root.

```bash
cmake -S . -B build-Release -DCMAKE_BUILD_TYPE=Release -DKERNELX_BUILD_BENCHMARKS=ON
cmake --build build-Release --target kernelx_schedule_benchmark --parallel 4
./build-Release/engine/kernelx_schedule_benchmark
```

For job index i starting at zero, arrival is i mod 25, burst is
1 + (i mod 9), and priority is i mod 7. The workload uses quantum 2,
switch cost 1 and no I/O. Each row runs a reference once and then measures
five fresh simulations with a steady clock. Each timed call includes PCB
creation, kernel execution, decision records, chart and metrics construction
and result creation. Input generation, comparison against the reference,
result destruction and printing are outside the timer. The harness checks
total CPU demand and full result equality.

Median wall time in milliseconds on the shared Debian x86-64 host with
GCC 14.2.0 in Release on 14 December 2026 was as follows.

| Policy | 100 jobs (ms) | 1,000 jobs (ms) | Events at 1,000 | Segments at 1,000 | Virtual ticks at 1,000 |
| --- | ---: | ---: | ---: | ---: | ---: |
| FCFS | 0.146 | 2.456 | 10,000 | 1,999 | 5,995 |
| SJF | 0.187 | 9.360 | 10,000 | 1,999 | 5,995 |
| SRTF | 0.258 | 16.443 | 10,000 | 1,999 | 5,995 |
| RR | 0.313 | 7.067 | 22,432 | 5,551 | 7,771 |
| Priority | 0.211 | 9.998 | 10,000 | 1,999 | 5,995 |
| Preemptive priority | 0.237 | 17.021 | 10,016 | 1,999 | 5,995 |

The 1,000 jobs need 4,996 CPU ticks under every policy. RR makes 2,775
handoffs here, compared with 999 for each other policy. Ranked policies
scan a long ready queue, and preemptive policies recheck switch targets.
These timings depend on the workload, compiler and machine. The virtual
ticks and event counts are deterministic. The earlier timer benchmark
measures a different workload.

## Day 7 · Time-travel costs

Run the [debugger benchmark](engine/benchmarks/debugger_benchmark.cpp) with
a C++20 Release build. It prints CSV. A replay mismatch fails the run.

```bash
cmake -S . -B build-Release -DCMAKE_BUILD_TYPE=Release -DKERNELX_BUILD_BENCHMARKS=ON
cmake --build build-Release --target kernelx_debugger_benchmark --parallel 4
./build-Release/engine/kernelx_debugger_benchmark
```

Two CPU-bound processes run Round Robin with quantum 2 and switch cost 1.
Each has a 200,000-tick burst. Four scheduled accesses exercise two frames,
a four-entry TLB and LRU replacement early in the run. Each measurement
stops at the specified event count. Longer runs mainly grow CPU and kernel
history. These timings do not predict a large process table or a large
pending queue.

### Recorded results

Measured on 14 December 2026 with GCC 14.2.0, CMake 3.31.6 and Release
optimization on a shared Linux x86-64 environment. Wall-clock measurements
are external to the simulation. The event counts and state checks are
deterministic. Timings vary with host load.

| Events | Interval | Snapshots | Est. MiB | Capture µs | Manual µs | Restore µs | Suffix µs | Full replay ms | Diff µs |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1,000 | 10 | 101 | 0.73 | 17.42 | 2.11 | 94.78 | 2.32 | 0.18 | 9.87 |
| 1,000 | 50 | 21 | 0.21 | 14.72 | 1.86 | 43.48 | 7.15 | 0.17 | 9.96 |
| 1,000 | 100 | 11 | 0.14 | 13.41 | 1.75 | 43.62 | 12.70 | 0.13 | 9.67 |
| 10,000 | 10 | 1001 | 8.55 | 163.03 | 2.86 | 449.89 | 10.10 | 1.67 | 91.19 |
| 10,000 | 50 | 201 | 2.30 | 138.69 | 2.51 | 461.88 | 13.21 | 1.34 | 87.04 |
| 10,000 | 100 | 101 | 1.50 | 120.57 | 2.64 | 404.24 | 19.74 | 1.36 | 86.92 |
| 100,000 | 10 | 10001 | 111.10 | 2595.50 | 3.74 | 7203.63 | 102.98 | 16.98 | 2244.19 |
| 100,000 | 50 | 2001 | 28.09 | 2369.87 | 4.39 | 6421.94 | 136.35 | 14.91 | 2270.93 |
| 100,000 | 100 | 1001 | 17.59 | 1751.05 | 3.96 | 6441.49 | 129.09 | 14.60 | 2127.77 |

- **Capture** measures a standalone schema-1 snapshot with independent
  history storage. At 100,000 events this represents 7,562,564 bytes of
  estimated value payload. Assignment includes releasing the preceding
  sample where applicable.
- **Manual** measures a manual checkpoint at the final automatic boundary.
  The complete prefix can be shared. This is a best case for incremental
  capture. It does not estimate the cost of copying changed state.
- **Restore** includes consistency checks, construction of a fresh manager,
  history materialization and replacement of the old live owner.
- **Suffix** measures replay of interval minus one events starting at the
  penultimate automatic checkpoint. Restore occurs outside this timer.
  The next step is executed afterward to verify equality with the final
  checkpoint. **Full replay** times one checked pass from position zero,
  excluding initial restoration and final equality checks.
- **Diff** compares initial and final snapshots and builds the CPU chart
  and structured differences. Except for full replay, each reported time
  is the median of five samples.
- **Est. MiB** sums new checkpoint value storage and block handles before
  the timed manual captures. A MiB is 1,048,576 bytes. The count includes
  the initial checkpoint. The estimate excludes container slack, tree
  node and allocator overhead, shared ownership control blocks, the live
  simulation, branch archive and temporary reconstruction buffers. It is
  not resident set size.

### Interpretation

The initial 128-value block implementation retained 94,631,729 estimated
bytes at 100,000 events with interval 50. Sharing completed directories
of smaller immutable blocks reduced this to 29,455,313 bytes on the same
workload. Standalone capture has more small blocks to construct. Restoring
still rebuilds the full log and validates its contents, so it can dominate
a short seek.

The default interval of 50 bounds replay from the nearest checkpoint to
49 events. Interval 10 bounds it to nine but uses more saved state. Interval
100 reduces storage and permits up to 99 replay events. Shorter intervals
do not guarantee a faster individual measurement on a shared host. The
[design guide](SNAPSHOT_DESIGN.md) describes what is copied and shared.
