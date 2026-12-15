# Day 9 performance baseline

15 December 2026. The reference was a clean `git archive` export of [35d0e06](https://github.com/Maddy2437/OS_Simulator/commit/35d0e069fed43d96f3da90a23f6250ee17966c63). No build products came from the working tree. GoogleTest source was cached. Local loopback HTTP, cold build directories, shared host, warm tool and npm caches. Timing and peak child RSS came from Python `time.perf_counter` and `resource.getrusage(RUSAGE_CHILDREN).ru_maxrss` in a fresh wrapper for each command. RSS measures the largest child, so parallel jobs can use more in aggregate.

## Environment

Debian 13.7 x86-64, AMD EPYC 9V74 80-Core Processor as reported by /proc/cpuinfo, 9 logical CPUs visible to nproc, 10,206,448 KiB MemTotal. GCC 14.2, CMake 3.31.6, Unix Makefiles, Emscripten 4.0.20, Python 3.12, Node 24.24.0, npm 11.21.3, Python Playwright 1.62.0 and headless Chromium 158.0.8127.0. Hardware allocation and contention can change.

| Unchanged build or run | Wall seconds | Peak child KiB |
| --- | ---: | ---: |
| Release configure | 0.584 | 16,964 |
| Native build with tests and benchmarks, 5 jobs | 28.379 | 402,624 |
| CTest, 200 passed | 0.511 | 19,692 |
| npm ci --prefer-offline --no-audit --no-fund | 12.652 | 274,168 |
| Clean npm run wasm | 18.928 | 235,564 |
| npm run build including incremental prebuild | 4.922 | 470,892 |
| npm test including pretest, 21 passed | 3.364 | 347,228 |
| Playwright smoke | 13.944 | 125,368 |
| Kernel benchmark | 3.975 | 112,644 |
| Scheduler benchmark | 0.351 | 8,064 |
| Debugger benchmark | 0.702 | 205,248 |

Vite emitted 990,514 bytes total including fonts, 548,594 WASM, 56,948 module glue, 287,191 application JS, 327 worker JS and 20,551 CSS. These are uncompressed file lengths.

## Baseline workloads

- Median kernel run throughput for 1K, 10K, 100K and 1M events was 10,559,439, 8,624,169, 6,896,538 and 4,046,620 events/s. This excludes insertion. RR with 1,000 jobs ran 22,432 events in 5.273 ms.
- At 100K events and interval 50, standalone capture took 1,472.54 µs, checkpoint 3.69 µs, restore 4,944.04 µs, full replay 13.15 ms. Estimated retained storage was 29,455,313 bytes.
- Using the Day 9 external probes against the original dist, one Node import and initialization took 13.180 ms with binary bytes already read. The two-job scenario took 1.928 ms and the 12-job workload 171.530 ms (medians of five after warmup). Full serialized views were 33,834 and 2,430,604 bytes.
- The first successful full browser scale check took 211.7 ms from navigation start through the opening assertions. Running to 8,436 events in Event Inspector took 353.3 ms with a 16.8 ms maximum sampled animation-frame gap. Three debugger visits took 211.4, 121.5 and 136.5 ms with 8,774 SVG paths each. Browser automation and frame alignment affect these times. Earlier profiling attempts caught incorrect assumptions in the new harness about event volume and page mounting. The final check waits for the chart and asserts its segment count.

## Reproduce

From the baseline export, activate the SDK and run

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DKERNELX_BUILD_BENCHMARKS=ON
cmake --build build -j5
ctest --test-dir build --output-on-failure
./build/engine/kernelx_benchmark
./build/engine/kernelx_schedule_benchmark
./build/engine/kernelx_debugger_benchmark
cd frontend
npm ci --prefer-offline --no-audit --no-fund
npm run wasm
npm run build
npm test
python3 tests/smoke.py
```

Pass the exported frontend/dist directory as the sole argument to the current `node tests/bench.mjs` and `python3 tests/scale.py` from the Day 9 frontend. Use the same GoogleTest source override on both builds if offline. See [candidate measurements](PERFORMANCE_BENCHMARKS.md).
