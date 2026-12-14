# Testing KERNELX

## Native targets

Run from the repository root in a POSIX shell with CMake 3.24+, a C++20 compiler and Make.

```bash
for mode in Debug Release; do
  cmake -S . -B "build-$mode" -DCMAKE_BUILD_TYPE="$mode" &&
  cmake --build "build-$mode" --parallel 4 &&
  ctest --test-dir "build-$mode" --output-on-failure &&
  "./build-$mode/engine/kernelx_demo" &&
  "./build-$mode/engine/kernelx_process_demo" || exit 1
done
```

To skip the GoogleTest dependency, configure a separate build with
`cmake -S . -B build-core -DBUILD_TESTING=OFF -DCMAKE_BUILD_TYPE=Release` and run
`cmake --build build-core`. For offline tests use a local GoogleTest CMake package
or pass `-DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=/absolute/path/to/googletest` pointing
to the unpacked source.

## Coverage

The native test executable contains 77 cases in 17 suites. Day 1's 19 cases
remain unchanged in `engine/tests/core_tests.cpp`. The 21 Day 2 additions live in
`dispatcher_tests.cpp` and `kernel_tests.cpp` in the same directory.

| Suite | Cases | Checks |
| --- | ---: | --- |
| Clock | 5 | Starts at zero, relative and absolute time, reset, invalid movement, overflow |
| Event | 3 | Typed payloads, IDs, timestamps and PID validation including I/O |
| Queue | 7 | Empty and size, ordering, invalid inserts, unique IDs, reset and volume |
| Engine | 7 | Day 1 API, stepping, run, history, reset and repeatability |
| Dispatcher | 5 | Routing, registration, missing handlers, self-removal and errors |
| Lifecycle | 9 | Valid and invalid controls, reentrancy, pause boundaries, exception isolation and recovery |
| Logging | 1 | Execution order, metadata, outcomes, bounds and reset |
| Execution | 2 | Same-tick follow-ups, bounded self-scheduling at the maximum tick |
| Determinism | 1 | Repeated dynamic workloads across three execution modes |

### Day 3 coverage

| Suite | Cases | Checks |
| --- | ---: | --- |
| Cancellation | 3 | Cancel by sequence, stable ties, completion on empty, removal during handling |
| Pcb | 3 | Ownership, metadata validation and all 50 state/cause pairs |
| ReadyQueue | 2 | FIFO, duplicate rejection, removal, clear and empty behavior |
| ProcessCalls | 8 | Fork, image replacement, invalid commands, child-specific wait, early exit and orphan behavior |
| Processes | 4 | Duplicate names, creation, unknown IDs, rejection, ready and running kills |
| Dispatch | 11 | Switch delay, cancellation, reservation, preemption, selector failures, overflow, pause preservation and related IDs |
| ProcessIo | 4 | Duration validation, invalid completions, blocked kill, same-tick conflicts and preemption before planned I/O |
| ProcessIntegration | 2 | Exact demo timeline, per-step invariants and repeatability across execution modes |

Day 3 cases live in `engine/tests/{cancellation,process_data,process_operations,process_manager}_tests.cpp`.
To rerun the original 40 tests and the new integration cases separately, use

```bash
./build-Release/engine/kernelx_tests --gtest_filter='Clock.*:Event.*:Queue.*:Engine.*:Dispatcher.*:Lifecycle.*:Logging.*:Execution.*:Determinism.*'
ctest --test-dir build-Release -R ProcessIntegration --output-on-failure
```

The [worked scenario](PROCESS_MANAGEMENT.md) checks queue membership against
each PCB, exclusive running ownership, reservation validity, time accounting,
block reasons and log indices after every step. Twelve reset runs alternate
between full runs, single steps and five-event batches. Every run compares the
full PCB map, IDs, transitions, event outcomes, CPU intervals and final kernel
state to a reference execution. A separate test fixes the expected timeline
independently, including 36 events ending at tick 18.

### Kernel determinism checks

- Three runs of 500 arrivals over 17 ticks match an independent stable sort.
- The 100,000-event queue test inserts groups of ten at descending timestamps
  and verifies every timestamp and insertion ID against a formula.
- Twelve runs begin with 100 arrivals over 11 ticks. Handlers add 100 same-tick
  requests and 100 later completions. Full execution, single steps and batches
  of seven followed by resume produce identical records. Every run ends in
  Completed at tick 12 with 300 attempts and zero pending events.
- A handler that enqueues a follow-up, requests pause and throws must leave
  Failed with the original exception, one failed record and the remaining work
  unexecuted. Reset is required. A second test covers nonstandard exceptions.

Run just the focused cases with
`ctest --test-dir build-Debug -R 'Determinism|RepeatedWorkload|ReverseTimestamps|Followups' --output-on-failure`.

Day 2 and Day 3 verification also ran the entire test binary under GCC AddressSanitizer
and UndefinedBehaviorSanitizer. This environment prevented LeakSanitizer from
running during test discovery. Leak detection was disabled for both discovery
and execution, so leak checking remains unverified. See the [daily log](DAILY_LOG.md)
for the exact invocation. Performance runs use an uninstrumented Release build
as described in [BENCHMARKS.md](BENCHMARKS.md).

## Browser checks

Run `npm ci` and `npm run build` in `frontend/`. The build runs TypeScript before Vite.
For optional smoke checks use a Python environment with Playwright and Chromium.
The following commands start at the repository root.

```bash
python3 -m venv .venv
. .venv/bin/activate
python -m pip install playwright
python -m playwright install chromium
python frontend/tests/smoke.py
```

If a compatible browser is installed, set `CHROMIUM_PATH` to its absolute executable
path instead of downloading another copy. The script serves only the built
`frontend/dist/` folder on an ephemeral loopback port. At 1440×960, 1024×768,
390×844 and 320×690 it checks navigation, clipboard access, disconnected state,
hash-based refresh, overflow and browser exceptions. It does not test an engine
connection. WASM, Vitest and cross-browser integration remain future work.
