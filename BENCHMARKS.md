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
