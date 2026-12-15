# Testing KERNELX

## Native targets

Run from the repository root in a POSIX shell with CMake 3.24+, a C++20 compiler and Make.

```bash
for mode in Debug Release; do
  cmake -S . -B "build-$mode" -DCMAKE_BUILD_TYPE="$mode" &&
  cmake --build "build-$mode" --parallel 4 &&
  ctest --test-dir "build-$mode" --output-on-failure &&
  "./build-$mode/engine/kernelx_demo" &&
  "./build-$mode/engine/kernelx_process_demo" &&
  "./build-$mode/engine/kernelx_schedule" --scenario D --algorithm srtf &&
  "./build-$mode/engine/kernelx_schedule" --scenario A --compare &&
  "./build-$mode/engine/kernelx_memory_demo" || exit 1
done
```

To skip the GoogleTest dependency, configure a separate build with
`cmake -S . -B build-core -DBUILD_TESTING=OFF -DCMAKE_BUILD_TYPE=Release` and run
`cmake --build build-core`. For offline tests use a local GoogleTest CMake package
or pass `-DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=/absolute/path/to/googletest` pointing
to the unpacked source.

## Coverage

The native test executable contains 205 cases in 45 suites. Day 9 added
[five System integration tests](docs/INTEGRATION_TESTS.md). Run
`bash scripts/ci.sh` for the release checks after installing the
[prerequisites](README.md#release-checks). Day 1's 19 cases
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

### Day 4 coverage

The scheduling suite adds 34 GoogleTests. The [algorithm cases](engine/tests/scheduling_tests.cpp)
use hand-derived PID sequences and end times. The [integration cases](engine/tests/scheduling_integration_tests.cpp)
check the results against kernel execution and independently calculated metrics.

| Suite | Cases | Checks |
| --- | ---: | --- |
| FcfsScheduling | 3 | Arrival and queue order, idle gaps, I/O, overhead and exact process metrics |
| SjfScheduling | 3 | Simultaneous eligibility, non-preemption, ties and next burst before I/O |
| SrtfScheduling | 4 | Multiple interruptions, exact remaining ties, cancelled endpoints, I/O and coincident completion |
| RoundRobinScheduling | 6 | Quantum bounds, natural endpoints, wakeups, requeue, late booking and single-owner slices |
| PriorityScheduling | 3 | Signed priorities, ties, interruption on arrival or wakeup and a finite starvation example |
| SchedulingComparison | 4 | Hand-worked scenario A metrics and paths, input isolation, replay, single-event and batch execution |
| SchedulingTimeline | 7 | Redirects, long switches, partial snapshots, malformed segments, expired-owner termination and exec |
| SchedulingLimits | 4 | Empty runs, invalid input, bounded execution, near-maximum ticks and 2,048 simultaneous jobs |

For each scenario A–F, all six policies run at costs 0 and 2. Four repeat
comparisons per configuration must equal the reference, including every
event payload and sequence, decision, segment, metric and final tick.
Tests match execution starts to CpuDispatch events, require full interval
coverage and compare per-PID CPU and blocked totals with workload inputs.
A separate test checks exclusive ownership, live chart accounting, reset
and delivery outcomes after steps and seven-event batches.

```bash
./build-Release/engine/kernelx_tests --gtest_filter='*Scheduling*.*'
python3 engine/tests/scheduling_oracle.py build-Release/engine/kernelx_schedule
```

The optional [Python checker](engine/tests/scheduling_oracle.py) uses only
the standard library. It simulates 200 small workloads with seed 497413
one tick at a time and compares all 1,200 CLI runs. It independently
accumulates waits, records dispatch and completion times, and matches
every tick of useful work, idle and switching plus switch counts. Inputs
include one to eight jobs, I/O, mixed signed priorities, quanta 1–5
and switch costs 0–4. The production simulator remains event driven.

### Day 5 coverage

The 32 additional GoogleTests cover the memory data model, translation,
lifecycle integration and replay. Run them independently after the build.

```bash
./build-Release/engine/kernelx_tests --gtest_filter='Memory*.*'
ctest --test-dir build-Release -R '^Memory' --output-on-failure
./build-Release/engine/kernelx_memory_demo
```

| Suite | Cases | Checks |
| --- | ---: | --- |
| MemoryConfig | 3 | Defaults, exact process limits, sizes, alignment and address widths |
| MemoryFrames | 2 | Lowest free and explicitly requested frames, ownership, exhaustion, release and reset |
| MemoryPageTable | 5 | Entry lifecycle, invalid operations, byte boundaries, large sizes and distinct missing-space outcomes |
| MemoryTranslation | 5 | Exact addresses, isolation, every offset with reversed frames, 64-bit arithmetic and all eight permission combinations |
| MemoryFaults | 3 | Unmapped versus nonresident, invalid addresses, unknown PIDs and protection failures |
| MemoryAllocation | 3 | Atomic failures, recovery after exhaustion, snapshot independence and utilization |
| MemoryLifecycle | 6 | Creation, termination, fork, exec, blocking, reset and 1,000 seeded allocation operations |
| MemoryEvents | 5 | Exact ordering, future PID regression, statistics, all six scheduling policies and deterministic replay |

The [data tests](engine/tests/memory_data_tests.cpp) cover values through
the largest unsigned 64-bit byte count. The [translation tests](engine/tests/memory_translation_tests.cpp)
independently calculate the expected PA for every byte in a 4,096-byte
space using shifts and masks. The mapping reverses 64 physical frames.
The [integration tests](engine/tests/memory_integration_tests.cpp) check
a reference set of free frames and all reverse mappings after each random
operation with seed 5019. Twelve batch sizes must reproduce the reference
history, detail records, translation results, faults, snapshots and kernel
state. The six schedulers must preserve their charts, metrics and decisions
with memory notices interleaved.

The [worked scenarios](MEMORY_MANAGEMENT.md) cover A and B with VA 554
mapping to PA 1322 and 42, C and D with missing and denied accesses,
E with all 64 frames occupied, and F with release and reuse. The demo
checks actual results and returns nonzero if its invariants fail.

### Day 6 coverage

The 29 paging cases exercise the [memory pipeline](PAGING_PERFORMANCE.md).
The original 143 cases run with their existing settings.

```bash
ctest --test-dir build-Release -R '^Paging' --output-on-failure
./build-Release/engine/kernelx_paging --demo
./build-Release/engine/kernelx_paging --belady
python3 engine/tests/paging_oracle.py ./build-Release/engine/kernelx_paging
```

| Suite | Cases | Checks |
| --- | ---: | --- |
| PagingTlb | 5 | Capacity, updates, process tags, LRU displacement, invalidation, flush and reset |
| PagingPolicy | 4 | Load and reference order, local eligibility, next use, ties, reset and incomplete input |
| PagingAccess | 5 | Exact offsets, cached permissions, partial pages, stale frame prevention and rejected operations |
| PagingFault | 3 | Exhaustion, local selection, no eligible victim, dirty eviction order and retry counts |
| PagingLifecycle | 4 | Explicit mapping changes, fork, exec, termination, reset, scheduler integration and 2,000 seeded operations |
| PagingTrace | 8 | File input, strict replay, zero denominators, exact frames and victims, comparison, cache independence and exhaustive Optimal validation |

The A–J demo uses the same C++ operations as the tests. A–C access
VA 554 from two processes and force a remap. D–F run 1,2,1,3,1,2 on
two frames with 5, 4 and 4 faults. G–H evict one dirty page. I compares
all six Belady runs. J terminates P1 and retains only the peer's line
and frame.

The [trace tests](engine/tests/paging_trace_tests.cpp) check each frame
transition against fixed expected sequences. They branch over every
possible victim for all 729 six-step strings of three page numbers in
two frames. Optimal must reach the minimum fault count in every case.
A 4,096-reference cycle over eight resident pages with four cache slots
produces 4,096 misses and eight faults. Repeated comparisons include
events, immutable details, faults, results and final snapshots.

The optional [Python checker](engine/tests/paging_oracle.py) uses only
the standard library. Seed 6091 generates 100 files with 64 operations
each, one to four processes, one to eight frames and varying TLB sizes
including zero. An independent list-based model checks before and after
frames, victims, write-backs, physical bytes, cache outcomes, totals
and printed ratios across 300 policy runs and 19,200 reference rows.

### Day 7 coverage

Run the 28 debugger tests independently of the previous 172 cases.

```bash
ctest --test-dir build-Release -R '^(Snapshot|Debugger|ReplayIntegration)' --output-on-failure
./build-Release/engine/kernelx_debugger_demo
```

| Suite | Cases | Checks |
| --- | ---: | --- |
| Snapshot | 8 | Empty, ready and completed states, rejected captures, six CPU policies, fork, wait, exec, cache rebinding, corrupt state, pending requests and Optimal cursor |
| Debugger | 11 | Metadata, automatic and manual checkpoints, every backward boundary, same-tick seek, history filters, divergent replay, bounds, budget and immutable blocks |
| DebuggerBranch | 3 | Independent futures, nested edits, root edits, cancellation, invalid edits and exact branch selection |
| DebuggerDiff | 2 | Reversed and identical comparisons, CPU segments, frame ownership, process creation and termination, dirty bits and TLB remapping |
| ReplayIntegration | 4 | Native execution at each position, long memory histories, failed-step recovery, cancellation and next insertion ID |

The [snapshot tests](engine/tests/snapshot_tests.cpp) independently restore
every event boundary for scheduling scenario F and the three paging policies.
They destroy the original TLB owner before a restored cache hit and verify
that only the destination PTE changes. Deliberately inconsistent images
must be rejected.

The [debugger tests](engine/tests/debugger_tests.cpp) repeat each of the 18
CPU and replacement policy combinations from initial and intermediate
snapshots. They compare full state, recorded metadata, Gantt segments and
scheduling metrics. The [integration tests](engine/tests/replay_integration_tests.cpp)
also step an ordinary process manager alongside the debugger. A 210-access
workload checks 207 evictions and 104 dirty write-backs across nonsequential
seeks near immutable block and directory boundaries.

The [demo](TIME_TRAVEL_DEBUGGER.md) exits nonzero on failed restoration,
undo, replay or branch checks. See [checkpoint measurements](BENCHMARKS.md)
for the 1,000, 10,000 and 100,000-event comparisons.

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

Day 2 through Day 7 verification also ran the entire test binary under GCC AddressSanitizer
and UndefinedBehaviorSanitizer. This environment prevented LeakSanitizer from
running during test discovery. Leak detection was disabled for both discovery
and execution, so leak checking remains unverified. See the [daily log](DAILY_LOG.md)
for the exact invocation. Performance runs use an uninstrumented Release build
as described in [BENCHMARKS.md](BENCHMARKS.md).

## Browser checks

With [Emscripten activated](docs/WASM_INTEGRATION.md), run the browser
suite from the repository root.

```bash
cd frontend
npm ci
npm run typecheck
npm test
npm run build
cd ..
python3 -m venv .venv
. .venv/bin/activate
python -m pip install playwright
python -m playwright install chromium
python frontend/tests/smoke.py
```

The [frontend test guide](docs/FRONTEND_TESTING.md) describes the 11
real-module service tests, 10 React tests, four Chromium viewport runs,
missing-binary test and local timing observations. Use `CHROMIUM_PATH`
to select an existing executable. The production smoke test exercises
the worker, debugger, scheduling, memory and reset across all views.
