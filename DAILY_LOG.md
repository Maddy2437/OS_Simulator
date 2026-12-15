# Daily log

## Day 1 · 13 December 2026 · Native foundation and dashboard

### Setup

The target was the existing public [Maddy2437/OS_Simulator](https://github.com/Maddy2437/OS_Simulator).
The initial remote had only `README.md` and its heading was preserved. The local
preflight work had no remote. The implementation started from the owner's
`312af74b95ad299c0b36c56affda6139aedf41fa` on main. No other GitHub repository
was created.

| Check | Result |
| --- | --- |
| Host | Debian 13 x86-64, GNU Make 4.4.1, GCC 14.2.0 with C++20, Python 3.12.16 |
| Git | 2.56.1, gh 2.46.0. `gh auth status` reported no CLI login. The authenticated GitHub connection verified Maddy2437 and write access. |
| Frontend tools | Node 24.24.0, npm 11.21.3, Playwright 1.62.0 available |
| Installed for native work | Workspace-local CMake 3.31.6 via pip. GoogleTest 1.15.2 via CMake FetchContent with SHA-256 check. |
| Frontend dependencies | React 19.3.1, TypeScript 5.9.3, Vite 7.3.8, Tailwind CSS 4.3.5, Zustand 5.1.0, Lucide, Inter and IBM Plex Mono. Exact resolution in the lockfile. |
| Browser | System launcher had a missing executable. Used isolated headless Chromium 158.0.8127.0 for QA. |
| Deferred | Emscripten was absent and unnecessary for this milestone. |
| Volume before setup | 20,957,446,144 bytes total, 770,531,328 used, 19,096,395,776 available |
| Volume after builds and QA | 1,372,078,080 bytes used, 18,494,849,024 available. Includes tools, dependency caches and generated builds outside version control. |

### Implementation and evidence

- Chose signed ticks with checked addition, a variant for typed payloads and
  queue-assigned insertion IDs. Rejected schedules preserve the next ID.
- Configured `kernelx_engine`, `kernelx_demo` and `kernelx_tests` with target warnings.
  [Testing instructions](TESTING.md) include Debug, Release and a tests-off build.
- Ran `cmake -S . -B build-Debug -DCMAKE_BUILD_TYPE=Debug`,
  `cmake --build build-Debug --parallel 4` and
  `ctest --test-dir build-Debug --output-on-failure`. Repeated with Release.
  Final runs each reported **100% tests passed, 0 tests failed out of 19**.
  The demo outputs compared byte-for-byte equal.

```text
t=0 #1 ProcessArrival(P1)
t=2 #2 ProcessArrival(P2)
t=5 #3 TimerInterrupt
```

- The initial npm development dependency download was interrupted. Retrying with
  cached metadata succeeded. `npm ci --prefer-offline --no-fund --no-audit`
  installed 86 packages. npm warned about the environment proxy setting and
  esbuild's install script. `npm run build` passed TypeScript and transformed 2,237
  modules. No API keys or paid services are used.
- Ran `python3 frontend/tests/smoke.py` with CHROMIUM_PATH set to the isolated
  executable. All four sizes passed, including menu navigation, copy, refresh,
  empty log, module previews, overflow and page error checks.
- Reviewed tracked paths and diffs, ran `git diff --check` and checked for common
  credential patterns. Native build products, dependencies and dist were excluded.
- Published via GitHub's Git API using the existing branch head as parent and a
  non-forced, expected-head update. Compared every tree hash with its local source.
  Fetched main with Git and verified the implementation and original ancestry.

### Verified commits on main

| Commit | Change |
| --- | --- |
| `312af74` | Original owner README |
| `6c4a371` | Project scope, ignore rules and rights notice |
| `1a55979` | Clock, typed events and deterministic heap |
| `a858e12` | Engine, demo and CMake |
| `54568f1` | GoogleTest integration and native cases |
| `bd9b599` | Architecture, design, model and browser contract |
| `215d927` | Dashboard, setup guide and browser test |

The handoff commit contains this log, README instructions, testing guide and
[project status](PROJECT_STATUS.md). Resolve its exact hash with
`git log -1 --format=%H -- DAILY_LOG.md` on the Day 1 checkout.

Day 2 has not started. Continue from main after a separate implementation prompt.

## Day 2 · 14 December 2026 · Discrete-event kernel

### Baseline

Inspected all engine headers, sources, tests, CMake files and Day 1 documentation.
The working tree was clean on main. `git fetch origin main` confirmed local and
remote at `1a910fc1f5623ce4de8835b573d8fc41738906ee`. Reconfigured and rebuilt
Debug and Release, ran CTest and the original three-event demo in both, and ran
`npm run build` in frontend. Each native configuration passed 19/19 tests and
the original demos matched at ticks 0, 2 and 5. The frontend build passed.
No Day 1 defect blocked work. The missing dispatcher, lifecycle and outcomes
were the planned extensions. The clock and queue needed no implementation changes.

### Implementation

- Extended the payload variant with validated I/O requests and completions.
  Registered callbacks can remove themselves and enqueue follow-ups.
- Added the six-state lifecycle and a shared execution loop for step, run, bounded
  batches and resume. Pause takes effect between events. Invalid reentry is rejected.
- Preserved the read-only history API and added indexed records with order,
  outcome and typed metadata. An escaping exception records failure and blocks
  execution until reset. The callback failure test covers pending follow-ups.
- Reworked the demo and frontend guide to illustrate generated events and a
  same-tick tie. No OS process manager or browser simulation was added.
- Added 21 GoogleTest cases and the opt-in `kernelx_benchmark` target.
  Resolved a compiler warning in the self-removal test by bracing the assertion.

### Verification

Ran the [Debug and Release commands](TESTING.md), enabling
`-DKERNELX_BUILD_BENCHMARKS=ON` in Release. Both CTest runs reported
**100% tests passed, 0 tests failed out of 40**. The original 19 cases remain.
Twelve repetitions of a dynamic workload yielded identical records across
full, single-step and batched execution, all completing at tick 12 with 300
events. The reverse-order queue test verified 100,000 events. Debug, Release
and tests-off demos matched exactly. A fresh Release export from published
commit `804760d` passed 40/40 tests and reproduced the demo with cached GoogleTest.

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

The initial sanitizer build reached discovery, where LeakSanitizer failed in
the traced environment. Rebuilding and executing with leak detection disabled
passed all 40 cases using AddressSanitizer and UndefinedBehaviorSanitizer.
Leak checking remains unverified. The following reproduces the successful run
with the unpacked GoogleTest sources from the Debug build.

```bash
cmake -S . -B build-sanitize -DCMAKE_BUILD_TYPE=Debug \
  -DFETCHCONTENT_SOURCE_DIR_GOOGLETEST="$PWD/build-Debug/_deps/googletest-src" \
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer -fno-pie" \
  -DCMAKE_EXE_LINKER_FLAGS="-no-pie"
ASAN_OPTIONS=detect_leaks=0 cmake --build build-sanitize --target kernelx_tests -j3
ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 ./build-sanitize/engine/kernelx_tests
```

Ran `./build-Release/engine/kernelx_benchmark` through 1,000,000 events.
Checked all four [benchmark rows](BENCHMARKS.md) against the emitted CSV.
The largest preloaded run took 295.778 ms at the median of five trials.
Ran `npm run build` again in frontend. TypeScript passed, Vite transformed
2,237 modules and the existing Playwright smoke script passed at 1440, 1024,
390 and 320 pixels wide using the isolated Chromium executable.

### Publication and handoff

Reviewed changed paths and diffs, checked whitespace and scanned for common
credential patterns and build artifacts. The CLI remained signed out.
Authenticated GitHub Git operations used non-forced expected-head updates
on the existing repository. Local and remote trees matched for each commit.
An independent fetch confirmed the new code descends from the Day 1 tip.

| Main commit | Change |
| --- | --- |
| `66f3e1e` | Typed handlers, safe removal and I/O payloads |
| `73c0547` | Lifecycle, event records, demo and setup guide |
| `a0004d6` | Lifecycle, stress and determinism coverage |
| `804760d` | Standalone benchmark |
| `297ebb7` | Model, architecture, tests and measured performance |

This handoff adds the current status and daily entry. On the Day 2 checkout,
`git log -1 --format=%H -- DAILY_LOG.md` resolves the handoff commit.
Day 3 has not started. The next prompt covers process management as outlined
in [PROJECT_STATUS.md](PROJECT_STATUS.md).

## Day 3 · 14 December 2026 · Process management

### Baseline

Inspected the existing kernel, headers, sources, tests, CMake and documentation.
The working tree was clean on `main`. Git fetch and the connected GitHub
repository confirmed the existing public Maddy2437/OS_Simulator with local
and remote main at `54b2119a540ca2806ed846a9c81a90a3bd7b27e7`. Rebuilt both
native configurations, ran CTest and the original demo, built the frontend and
ran its browser checks. Debug and Release each passed 40/40, the original
demo finished at tick 8 and all four Chromium sizes passed. No blocking
Day 2 defect was found.

### Implementation and decisions

- Added cancellable deadlines to the existing heap. Cancellation removes
  pending work without advancing time or reusing IDs. No second queue was added.
- Added strongly typed PIDs, noncopyable table-owned PCBs, an explicit transition
  matrix and a unique FIFO ready queue. Duplicate names are permitted.
- Integrated a single CPU, switch reservations and delays, elapsed-time
  accounting, CPU slices, timed I/O and cancellation. First dispatch and
  dispatch after idle are free. A direct handoff to another PID pays overhead.
- Added simulated fork, exec, child-specific wait and exit. The educational
  simplifications and worked trace are in [PROCESS_MANAGEMENT.md](PROCESS_MANAGEMENT.md).
- Added a separate native demo while preserving the original one. The frontend
  remains disconnected. No additional packages or scheduling policies were added.

### Defects found and results

The first 74-case run exposed a failure in same-PID preemption. Cancelling
the last pending CPU deadline briefly completed a paused simulation. Posting
replacement work before cancellation preserved the pause state. Regression
tests cover preempt, exec, block, exit and kill. Selection after a manual
command now runs inside a kernel callback so an exception enters Failed.
Additional checks cover lost reservations, duplicate wakeups, blocked kills,
earlier timers sharing an endpoint tick and signed time overflow.

Ran the [build and test commands](TESTING.md) in Debug and Release, including
`kernelx_demo`, `kernelx_process_demo` and the filtered Day 2 suite. Final
CTest in each configuration reported **100% tests passed, 0 tests failed out
of 77**. Both original 40-case runs passed and the Day 2 demo output matched
the baseline byte for byte. The 37 additions include all 50 process
state/cause pairs. Twelve deterministic workload repetitions compared all
PCBs, kernel records, CPU intervals, final time and IDs. The process demo
completed at tick 18 with 36 delivered events, four CPU intervals and
completion ticks 18, 7 and 13 for P1, P2 and P3.

Reused the Day 2 sanitizer configuration. With leak checks disabled, all
77 cases passed under ASan and UBSan. The frontend production build
(`cd frontend && npm run build`) and Playwright checks at widths 1440,
1024, 390 and 320 passed. A clean Release export of published commit
`e94c476` rebuilt with cached GoogleTest, passed 77/77 and reproduced both demos.

The original timer workload remained correct but measured slower. The first
Day 3 representation increased event size from 24 to 40 bytes. Compacting
the optional related PID brought it to 32 bytes on GCC 14.2.0. The final
paired one-million-event medians were 249.946 ms for Day 2 and 368.893 ms
for Day 3. [BENCHMARKS.md](BENCHMARKS.md) records the residual regression
and measurement limits.

### Publication

Reviewed diffs and tracked paths, checked whitespace, common credential patterns
and build artifacts. Authenticated GitHub Git operations used non-forced
expected-head updates on the original main. Matched Git trees for every
published change and verified the code and original ancestry independently
with Git fetch.

| Main commit | Change |
| --- | --- |
| `4579ebb` | Cancel pending kernel events by sequence |
| `5d6c4d6` | Process table, PCB state rules, strong IDs and ready queue |
| `e4e629b` | CPU ownership, switch reservations and saved slices |
| `e536e33` | Admission, dispatch, I/O, termination and process demo |
| `643a759` | Simulated calls and child relationships |
| `394b5da` | Pause preservation, lifecycle and integration tests |
| `e6c452b` | Selector error containment |
| `e94c476` | Compact process notices and related-ID coverage |
| `f35a979` | Process model, test guide and measured performance changes |

This log and [project status](PROJECT_STATUS.md) form the handoff commit.
Run `git log -1 --format=%H -- DAILY_LOG.md` on the Day 3 checkout to resolve
its SHA. Day 4 scheduling work has not started.

## Day 4 · 14 December 2026 · CPU scheduling

### Baseline

Started from a clean main at `c83513908cb451f444a1b97073249b96ffa9263f`.
Fetched and checked the existing GitHub repository, branch, permissions and
history. Reviewed project status, prior work, architecture, process model,
kernel handlers, CPU accounting, CMake configuration and tests. The original
77/77 cases passed in Debug and Release. Kernel and process demos matched
across builds, ending at ticks 8 and 18 with 6 and 36 events respectively.
The production frontend and four Chromium smoke checks passed.

### Changes and decisions

- Added six policies with a shared read-only contract. Equal keys use ready
  insertion order. Preemptive comparisons require strict improvement.
- The immediate selector could reserve the first same-tick arrival before
  other contenders became ready. Added an opt-in SchedulingPoint event
  and a distinct QuantumExpired interrupt on the existing heap. The original
  selector and process demo retain their behavior. All policies use the
  existing process table, queue, switch manager and clock.
- Used the next I/O boundary or exit as the burst end. Rechecked preemptive
  reservations on switch completion. Separated CPU work, idle time and
  overhead in the chart. Cross-checked PCB wait and blocked durations.
- Added decision records, six input scenarios, custom process arguments,
  independent comparison runs, a bounded simulation API and a CLI.
  Added a reproducible [benchmark](BENCHMARKS.md) and updated the
  [policy](CPU_SCHEDULING.md) and [metrics](SCHEDULING_METRICS.md) guides.

### Findings and verification

One test initially added two blocked ticks to an 11-tick preemptive
priority workload. Another process ran for those two ticks, so the
correct finish was 11. Corrected the test expectation. A long-burst CLI
check exposed joined columns and throughput rounded to zero. Added
explicit spacing and six significant digits. The engine retains full
integer durations and double-precision reported rates.

| Check | Result |
| --- | --- |
| Debug and Release CMake builds with warnings | Both passed. 111/111 GoogleTests in each. |
| Separate test filters | 40 kernel, 37 process and 34 scheduling cases passed in both modes. |
| ASan and UBSan | 111/111 passed with `ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1`. Leak detection remains unverified. |
| Tests disabled | Release library and demos built. Comparison output matched the tests-enabled build. |
| Native demos | Day 2 and Day 3 outputs matched baseline byte for byte. Scenario D under SRTF finished at 13. |
| Scheduling CLI | All six scenarios under all six policies and comparison reports matched across builds. Thirteen malformed inputs returned errors. |
| Independent oracle | 200 deterministic workloads × 6 policies matched every occupancy tick, wait, first response, completion and switch count in Debug and Release. |
| Repeatability | Four repeats per policy, scenario and cost (0 or 2) matched full results. Single steps and batches also reproduced scenario F. |
| Frontend | `npm run build` passed, and Playwright checked 1440, 1024, 390 and 320 pixel viewports. |
| Performance | Timed five Release runs per policy and size after one reference run. All repeats matched the reference. |

With zero switch cost, scenario A gave SRTF an average wait of 3.5 ticks,
compared with 4 for SJF. With a one-tick cost, SJF averaged 5.5 and SRTF
averaged 6. The extra handoff affected all waiting jobs. See the
[test guide](TESTING.md) for commands, expected values and limits.

### Publication and handoff

Checked the staged changes for whitespace, generated artifacts and common
credential patterns. Published through the authenticated GitHub connection
using non-forced, expected-head updates on the existing main branch. Compared
the local and remote Git tree IDs for each change. Fetched main and verified
that the Day 3 commit remains an ancestor.

| Main commit | Change |
| --- | --- |
| `0874fcc` | Six policies, stable comparisons and structured decisions |
| `dfa945b` | Process integration, scheduling points and quantum deadlines |
| `98b504e` | Execution timelines, metrics and isolated comparison |
| `4349045` | Scheduling demo and CLI |
| `31a4b1f` | Algorithm and timeline examples |
| `57ffd32` | Integration tests, limits, replay and accounting |
| `40c7682` | CLI precision and column separation |
| `fc48363` | Independent oracle and benchmark |
| `1b00a3e` | Technical guides, architecture and benchmark data |

A clean export of fetched commit `1b00a3e63b4676768ca17fc5171f2ead93a24a60`
rebuilt in Release using cached GoogleTest sources. All 111 tests and
1,200 oracle checks passed again. Both legacy demos, the SRTF demo and
scenario A comparison matched. Event counts, segment counts and elapsed
ticks reproduced across all benchmark rows.

This handoff updates only the log and [status](PROJECT_STATUS.md). Resolve
its SHA with `git log -1 --format=%H -- DAILY_LOG.md` on the Day 4 checkout.
Day 5 memory management has not started.

## Day 5 · 14 December 2026 · Virtual memory and paging

### Day 4 baseline

Verified the existing public repository and clean main checkout at
`d0ff7dae3f6b2ed57594399ec1556b4d9769bb39`. Reviewed the project status,
log, architecture, process and scheduling guides, kernel event ordering,
process transitions, scheduling code, tests and CMake targets. Debug and
Release passed all 111 tests. The tests-off and sanitizer runs, scheduler
oracle, CLI input checks, native demos, frontend build and four browser
viewports passed. Captured baseline demo outputs for comparison.

### Implementation

- The new [memory module](MEMORY_MANAGEMENT.md) validates typed addresses,
  exact process limits, page geometry and physical bounds. Defaults are
  16-bit virtual and physical widths, 256-byte pages, 16 KiB of simulated
  physical memory, 64 frames and up to 256 pages per process.
- Sparse entries and frame ownership avoid allocating memory for simulated
  byte capacity. A resident PTE has an optional PFN, independent read,
  write and execute rights, a dirty bit and a referenced bit. Invalid
  accesses have a typed reason and no physical address.
- Process creation and termination carry typed memory lifecycle tags on the
  existing notifications. Detailed page, access and fault records are
  referenced from compact notices on the same heap. SimulationEvent still
  measured 32 bytes on this GCC build. There is no second event queue.
- Processes receive private empty tables on creation, fork and valid exec.
  Cleanup releases pages in VPN order. Snapshot and fault inspection are
  available directly in C++. No scheduler source or frontend source changed.
- Added [six native scenarios](engine/src/memory_demo.cpp), updated the
  [architecture](ARCHITECTURE.md), [event model](SIMULATION_MODEL.md),
  [process semantics](PROCESS_MANAGEMENT.md) and [test guide](TESTING.md).

### Findings and validation

The first configuration build emitted a signedness warning in the width
comparison. Made the bounded bit-count conversion explicit. A regression
test then reproduced a history attribution bug. Accessing an unknown PID
before creating it at the same tick attached the earlier failure to the
new PCB at delivery time. The handler now consults the original translation
status. The fault stays in the global kernel log. The regression test and
the full suite passed after the change.

| Check | Result |
| --- | --- |
| Debug and Release CMake builds | 143/143 GoogleTests in 33 suites in each mode. No compiler warnings in the final builds. |
| Independent suite filters | 40 kernel, 37 process, 34 scheduling and 32 memory tests passed in both modes. |
| Edge cases | Checked all 4,096 bytes in a reversed mapping, every permission combination, invalid geometry, partial pages, 64-bit bounds and frame exhaustion. |
| Ownership and replay | Verified 1,000 seeded operations against a reference free set, 12 replay batch sizes and isolation across all six policies. |
| Regression | Kernel, process and scheduling CLI output matched the baseline. The Python oracle matched 1,200 schedules per build. Scheduling benchmark event, segment and tick counts matched Day 4. |
| Sanitizers | 143/143 tests passed. The memory demo matched. Used `ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1`. Leak checking remains unverified. |
| Tests off | Release library and demos built with `BUILD_TESTING=OFF`. Memory output matched both test builds. |
| Browser | `npm run build` and Playwright checks at widths 1440, 1024, 390 and 320 passed. |
| Documentation | Compiled and executed the C++ mapping and retry example. Checked local Markdown links. |

At tick 2 the demo translated byte 554 to 1322 in P1 and 42 in P2.
P1's byte 1834 was unmapped. A write to its protected byte 554 failed.
Neither failure returned a PA. VPN 70 exhausted the 64-frame pool.
P1 released 63 frames, P2 retained PA 42 and reused PFN 1. At tick 10
there were three successes, two faults including one permission violation,
and 64 free frames.

### Publication and Day 6 handoff

Reviewed changed files, paths, whitespace, credential patterns and native
build logs. Used authenticated, non-forced GitHub updates with expected
parent checks on the original main. Verified each commit's tree against
the tested local content and checked the existing Day 4 ancestry.

| Main commit | Change |
| --- | --- |
| `1ec03f1` | Memory geometry, address types and sparse frame allocation |
| `43e2ebb` | Private page tables and checked address translation |
| `5b24f65` | Memory commands, fault events, snapshots and process lifecycle |
| `b9097a7` | Native A–F memory demonstration |
| `7e13d30` | Translation, permission matrix, exhaustion and fault tests |
| `0de9045` | Cleanup, replay, scheduler and frame ownership tests |
| `ba80c6e` | Regression fix for failed lookups before PID creation |
| `6e19c1a` | Memory guide, event order, architecture and validation procedures |

A fresh source export of fetched GitHub commit
`6e19c1aaf2dd1a5e4ba0aa246a4d667d85bef7e9` rebuilt in Release with
cached GoogleTest sources. It passed all 143 tests and 1,200 independent
scheduler checks. Native demos, comparison output and scheduling benchmark
counts reproduced. The final handoff changes only this log and
[project status](PROJECT_STATUS.md). Resolve its hash on the Day 5 checkout
with `git log -1 --format=%H -- DAILY_LOG.md`.

Day 6 covers the TLB and page replacement. Neither was started.

## Day 6 · 14 December 2026 · TLB and page replacement

### Baseline

Fetched and verified the existing main at `76a93284e9e184ed8e9e9eece36b8f50e62c2bbb`.
Read the project log, status, architecture, memory and event guides and
inspected the Day 5 code, CMake targets and tests. The original 143 cases
passed in Debug, Release and ASan/UBSan with leak checking disabled.
Tests-off Release, native demos, scheduler comparison and benchmark counts,
1,200 scheduler oracle runs per mode, the production frontend and four
Chromium viewport checks passed. No earlier subsystem required a rewrite.

### Implementation

- Integrated a PID/VPN-tagged translation cache with the existing translator.
  A hit uses cached permissions and PFN and sets flags on the live PTE.
  Remapping, protection changes, teardown and exec invalidate stale lines.
- Added FIFO, LRU and offline Optimal behind one policy interface. The live
  frame allocator supplies eligible owners. Manual mode preserves previous
  behavior. Demand mode checks reservation and rights before servicing
  a fault, records dirty evictions, reuses the exact PFN and retries once.
- Kept the existing simulation clock and event queue. Added immutable
  reference records, typed notice details, performance snapshots and a
  [trace CLI](engine/src/paging.cpp) for comparisons. The [guide](PAGING_PERFORMANCE.md)
  includes actual FIFO frame transitions. No frontend code changed.

### Measured results

| Check | Result |
| --- | --- |
| Debug and Release | GCC 14.2, CMake 3.31.6, 172/172 tests in 39 suites in each mode. No compiler warnings in the final builds. |
| Suite filters | 40 kernel, 37 process, 34 scheduling, 32 Day 5 memory and 29 paging tests passed. |
| Sanitizers | 172/172 passed under ASan/UBSan with `ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1`. LeakSanitizer remains unavailable under the execution environment's tracing restriction. |
| Pressure and isolation | 2,000 seeded operations checked TLB entries, permissions, access bits and frame ownership. Same-tick dirty replacement left all six CPU schedules unchanged. |
| Optimal | Exhaustive branching confirmed the minimum fault count for every one of 729 six-step traces over three pages and two frames. |
| Independent checks | 100 seeded files × 3 policies × 64 references matched the Python paging model. The scheduler checker matched 1,200 runs per build. |
| Demos and benchmarks | Debug and Release paging output agreed. Existing CLI and demo results and scheduler benchmark counts matched the baseline. Tests-off Release passed the paging oracle too. |
| Browser | TypeScript and Vite production build and Playwright checks passed at 1440, 1024, 390 and 320 pixels. |
| Documentation | Ran the guide's C++ example with assertions on PA 42, PA 43, a TLB hit and the dirty bit. Checked local Markdown links. |

The A–C scenarios translated P1 byte 554 to PA 42 twice, with a miss then
a hit. P2 resolved the same byte to 298. After eviction P1 missed and
reloaded into PFN 1 at PA 298. On two frames, D–F returned 5 FIFO faults,
4 LRU faults and 4 Optimal faults. G–H produced one dirty eviction and
one write-back. In I the three/four-frame fault pairs were 9/10 for
FIFO, 10/8 for LRU and 7/6 for Optimal. J retained one peer translation
and one occupied frame after terminating P1.

### Publication and handoff

Reviewed the diff, changed paths, whitespace and credential patterns.
Published through non-forced updates to the existing main with parent
checks. The commits below preserve the verified Day 5 ancestry.

| Main commit | Change |
| --- | --- |
| `f3ff5fb` | Process-tagged LRU translation cache and invalidation |
| `2445ed9` | FIFO, LRU and trace-validated Optimal selection |
| `13437a2` | Demand paging, dirty eviction, TLB integration and performance history |
| `f0818ea` | Experiment runner, trace file and native CLI |
| `e6cd4b8` | Paging tests, Belady transitions and exhaustive lower-bound checks |
| `99a7620` | Independent paging CLI checker |
| `3ca2bda` | Technical guides, event order and measured comparisons |

Fetched `3ca2bda21b24d56a6633806e14b15aa4db7dabeb`,
checked the source tree against the tested checkout and built a fresh
Release export with cached GoogleTest sources. All 172 tests, the 300
paging comparisons, 1,200 scheduler comparisons, demo output and benchmark
counts passed. The final handoff changes only this log and [status](PROJECT_STATUS.md).
Use `git log -1 --format=%H -- DAILY_LOG.md` on the Day 6 checkout for
the handoff commit. Day 7 awaits its own brief.

## Day 7 · 14 December 2026 · Time-travel debugger

### Baseline

Verified a clean main checkout and the remote Day 6 commit
`a664120fe689529d05ccf76d1fde58008e63b217`. Reviewed the implementation,
event ordering, simulator and architecture guides, tests and CMake.
Day 6 documents TLB and page replacement together in
[PAGING_PERFORMANCE.md](PAGING_PERFORMANCE.md). Baseline Debug, Release
and ASan/UBSan passed all 172 tests. Native demos, benchmark counts,
tests-off Release, both independent CLI checkers, production frontend and
four viewport checks passed.

### Implementation and findings

- Memory commands previously mutated state before their notices reached
  the logger. Replaying a notice alone could never reissue a translation.
  Added AccessRequested on the original event heap to execute a scheduled
  access through the normal memory pipeline. Existing immediate APIs remain.
- Added schema-1 [snapshots](SNAPSHOT_DESIGN.md), a checkpoint manager,
  validation and restoration into a fresh owner. This rebinds callbacks
  and TLB references and rebuilds the allocator cursor and Optimal index.
  The codec rejects custom selectors and partial or failed dispatches.
- Added [controller operations](TIME_TRAVEL_DEBUGGER.md), live and archived
  history, position and tick navigation, typed branch edits and structured
  diffs. State comparison uses the scheduler's existing Gantt builder.
  The [replay contract](REPLAY_MODEL.md) distinguishes insertion sequence
  from execution order and never steps the clock backward within a run.
- Measured full and incremental capture, restore, replay and comparison for
  1,000, 10,000 and 100,000 dispatches at three checkpoint intervals.
  Grouping completed history blocks reduced estimated retained snapshot
  payload from 94,631,729 to 29,455,313 bytes at 100,000 events and interval
  50. The final sample took 6.42 ms to restore, 0.136 ms to replay the
  49-event suffix and 14.91 ms to replay the entire 100,000-event prefix.
  See [benchmark methods and results](BENCHMARKS.md).

### Verification

| Check | Result |
| --- | --- |
| Native | CMake 3.31.6 and GCC 14.2, Debug and Release, 200/200 tests in 44 suites. Final builds had no compiler warnings. |
| Suite filters | 40 kernel, 37 process, 34 scheduling, 32 memory, 29 paging and 28 debugger tests passed independently in both modes. |
| Replay | All 18 scheduler and page policy combinations matched on repeated replay. Native execution matched debugger state after each event of workload F under all six schedulers. |
| Invariants | Every boundary in the scheduling and paging cases resumed correctly. Checked destroyed original owners, PTE rebinding, malformed images, same-tick steps, branch isolation and failure rollback. |
| Long memory history | 210 accesses, 207 evictions and 104 write-backs matched ordinary process-manager execution after nonsequential seeks. |
| Regression | Native demos matched their baseline outputs. Each build matched all 1,200 scheduling comparisons and 300 paging runs covering 19,200 rows. Scheduling benchmark counts matched. |
| Sanitizers | 200/200 passed under ASan and UBSan with `ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1`. Leak detection remains unverified. |
| Tests off | Release library and demos built without GoogleTest. Paging and debugger demo output matched. |
| Browser | Production build and Playwright checks passed at 1440, 1024, 390 and 320 pixels. No frontend changes. |
| Documentation | Compiled and executed the C++ guide example with assertions. Checked relative Markdown links. |

The five experiments restored position 42 with five pending events and
two resident pages. Stepping to position 43 produced 16 pending events
and one dirty write-back. Undo recovered the exact earlier state. From
position 22 the next 95 dispatches reproduced the original state, history
and Gantt chart at tick 17. The tick 1 to 4 diff showed two changed frames,
three changed pages, three changed TLB entries and two additional faults.
The extra job branch ended at tick 23 after 134 events. Returning to the
parent preserved its 117 events.

### Publication and handoff

Reviewed the changed paths, diff, whitespace, build warnings and credential
patterns. Updated the existing main using expected parent checks without
force. Verified the tested source tree and Day 6 ancestry.

| Main commit | Change |
| --- | --- |
| `3b69c36` | Scheduled memory commands and replacement state |
| `a3c942d` | Snapshot schema, validation, restoration and boundary tests |
| `150f2b0` | Debugger navigation, event replay, timeline, branches, state comparison and demo |
| `2c06936` | Debugger integration tests and checkpoint benchmarks |
| `6840786` | Immutable history directories and space for replay appends |
| `c8364fc` | CPU deadline and performance validation, native comparisons and long traces |
| `37c1af1` | Debugger, replay, design, test and benchmark guides |

Fetched `37c1af1208aef1a8dbae86adacb00890282b1564` and built a fresh Release
export with cached GoogleTest sources. All 200 tests, the native demos
and both CLI checkers reproduced. All nine debugger benchmark runs
passed their internal state checks and matched the checkpoint counts
and payload sizes. Only this log and [status](PROJECT_STATUS.md) changed
in the final handoff commit. On the Day 7 checkout its SHA is available
with `git log -1 --format=%H -- DAILY_LOG.md`.

Day 8 will address visualization. Browser integration remains unimplemented.

## Day 8 · 14–15 December 2026 · WebAssembly and interactive views

### Baseline

Checked local and remote `main` at `a22c50458f2b845d810b60f61d966248969626c3`.
Inspected the C++ sources, tests, CMake targets, documentation, preview
dashboard and its dependencies. The [audit matrix](docs/FRONTEND_ARCHITECTURE.md)
records the six existing native capabilities. The browser binding was empty.
Before edits, Debug and Release each passed 200 tests. Native demos,
1,200 schedule checks, 19,200 paging rows, the frontend production build
and the original Playwright smoke test at four widths passed.

### Integration

- Linked the existing library to an Emscripten 4.0.20 Embind session.
  Addressed wasm32 size and iterator warnings in native code. The bounded
  [interface](docs/ENGINE_INTERFACE.md) uses structured values and safe
  integer checks. Generated JS glue, binaries and build trees stay outside Git.
- Added worker initialization, serialized requests, bounded playback, pause
  between batches, history deltas, stale-result handling and Zustand state.
  The initial mixed scenario runs through tick 24. Reset loads event zero.
- Replaced previews with six pages and added seven workload inputs, trace
  editing, scheduling comparisons, memory probes on recovered state, event
  filtering and paginated history. Integrated seek, undo, checkpoints,
  snapshot differences and add-job branching.
- The first jsdom run resolved the generated binary against an HTTP URL.
  Tests now supply the actual local binary bytes. A dialog-close error was
  fixed by checking the open state. A Playwright locator matched snapshot
  options and the visible row, so the assertion now targets the visible label.

### Results

Native Debug, Release and tests-off Release builds passed. All 200 tests
passed in Debug, Release and ASan/UBSan with leak checking disabled. The
original demos matched their baseline outputs. Both independent checks
passed in Debug, Release and a clean Release export. The clean export used
cached GoogleTest sources, a fresh `npm ci` and its own CMake build trees.

The [browser tests](docs/FRONTEND_TESTING.md) passed type checking, all 21
Vitest cases, production packaging and Chromium workflows at 1440×960,
1024×768, 390×844 and 320×690. Blocking WASM also produced the expected
error and disabled controls. The Vite dev worker ran the mixed workload
through position 415 at tick 64. The clean production directory matched
the working build byte for byte.

At position 42 the debugger showed two faults and two resident frames.
Position 43 recorded the dirty victim and write-back. Undo restored the
original mapping. Forward replay matched the recorded events and state at
position 117, tick 17. The three-tick job branch completed at position 134,
tick 23. The native paging comparison produced 9/10 FIFO, 10/8 LRU and
7/6 Optimal faults with three/four frames.

### Publication and handoff

Reviewed diffs, changed paths, generated-file exclusions, credential
patterns, whitespace and documentation links. Published to the existing
main branch through the GitHub Git API with a checked parent and a
non-forced update. Fetched the commits back and verified the source tree.

- [e14ce25](https://github.com/Maddy2437/OS_Simulator/commit/e14ce252af5e2be92c3d3163cb9813c8dbe8943f) adds the native browser binding and portability fixes.
- [e12d0d6](https://github.com/Maddy2437/OS_Simulator/commit/e12d0d660bdc3331caea49e108eac7c1bf67d1b8) adds the worker, typed service and workload inputs.
- [5f87b98](https://github.com/Maddy2437/OS_Simulator/commit/5f87b9887f32107d993e61706b0a4296203c9db7) connects the interactive views and end-to-end tests.
- [ee211e2](https://github.com/Maddy2437/OS_Simulator/commit/ee211e2f7bee6f3cac8a2af1fcdcdfe21b1cbc9e) documents the build, architecture, UI and validation.

The final handoff changes this log and [project status](PROJECT_STATUS.md).
Run `git log -1 --format=%H -- DAILY_LOG.md` on the Day 8 checkout to
resolve that revision. [Browser limitations](docs/KNOWN_LIMITATIONS.md)
remain documented. Day 9 has not started.

## Day 9 · 15 December 2026 · Release stabilization

### Baseline and triage

Verified clean main at 35d0e069fed43d96f3da90a23f6250ee17966c63 and reproduced the
Day 8 suite in a clean export. Recorded [timings](docs/PERFORMANCE_BASELINE.md)
and [inventory](docs/PROJECT_HEALTH_AUDIT.md). No prior workflow existed.

### Changes and checks

- [d30459a](https://github.com/Maddy2437/OS_Simulator/commit/d30459ad71db12734c593b28c48908e462e26494)
  fixed a late switch recipient, a bypassed RR deadline, malformed WASM payloads,
  superseded inspections and rejected-command recovery. Added five system tests,
  five frontend tests, reset and load-failure coverage, scale checks and benchmarks.
  Grouping debugger paths reduced the paired median navigation time from
  116.0 to 37.3 ms. The candidate million-event kernel median was slower.
- [069e4ba](https://github.com/Maddy2437/OS_Simulator/commit/069e4ba45260fd262bde87f898e81a2b0395344a)
  added the [passing hosted validation](https://github.com/Maddy2437/OS_Simulator/actions/runs/49453423838).
  [ebb3732](https://github.com/Maddy2437/OS_Simulator/commit/ebb37328e869550af98ea7687af5c99643e51b1a)
  added a hosted sanitizer job. Local LeakSanitizer failed at process teardown
  under tracing. Hosted detect_leaks=1 passed all 205 tests. Pinned action
  revisions for the handoff after reviewing runner runtime warnings.
- Debug and Release each passed 205 GoogleTests. Independent oracles matched
  1,200 schedules and 19,200 reference rows. Real WASM, TypeScript, Biome,
  26 Vitest cases, four viewport journeys, synchronization, missing-binary
  and browser scale checks passed. npm audit reported zero vulnerabilities.
- The [release decision](docs/RELEASE_READINESS.md) records outstanding P2/P3
  items. No Day 10 work started. Find this handoff with
  `git log -1 --format=%H -- DAILY_LOG.md`.

## Day 10 · 15 December 2026 · Public release candidate

- Audited clean main at d93ab04, the Day 9 conditional decision, actual source, workflows and release history. Retained the existing rights-reserved license and avoided a stable designation.
- Added keyboard access to the simulation, a seven-preset launcher, production notices, real screenshot capture and a live-site test. [fd6c70d](https://github.com/Maddy2437/OS_Simulator/commit/fd6c70de82c6f07f9e0e14100d76131cee67d00e) also gates prerelease packaging on both validation jobs.
- Clean local Release and WASM builds passed. 205 native tests, 26 frontend tests, 1,200 schedules, 300 paging traces and seven complete preset replays passed. Recorded 11 real captures including a mobile dashboard. See [validation and timings](docs/FINAL_VALIDATION_REPORT.md).
- Staged the production bundle on gh-pages at 0bed728. [Pages](https://github.com/Maddy2437/OS_Simulator/actions/runs/49492270724) deployed it. Local public access failed with ERR_EMPTY_RESPONSE. [Hosted Chromium](https://github.com/Maddy2437/OS_Simulator/actions/runs/49492492260/job/152362319215) verified the actual site including rewind and hash reload. The separate hosted sanitizer job passed.
- Reconciled the README, diagrams, setup, [demo guide](docs/DEMO_GUIDE.md), [final report](docs/FINAL_PROJECT_REPORT.md) and [release notes](docs/RELEASE_NOTES.md). Cross-browser testing, persistence and sustained memory testing remain open. The release workflow checks the tag against the tested commit and the two downloadable assets. See [release history](https://github.com/Maddy2437/OS_Simulator/releases) for the publication record.

## Final acceptance · 15 December 2026

Cloned rc.1 from origin and reproduced three issues with new regression tests. Corrected context-switch destinations, branch workload editing and same-tick checkpoint comparison in [6982f66](https://github.com/Maddy2437/OS_Simulator/commit/6982f66455366e828679fc0de114d0c1ef5230e2). A second GitHub clone passed 205 native and 29 web tests, both independent oracles, all seven preset replays and the complete 117-event browser journey. [Hosted checks](https://github.com/Maddy2437/OS_Simulator/actions/runs/49571955749) covered sanitizers, the rc.1 checksum and the corrected Pages site. Kept rc.1 intact and prepared rc.2 with its own release checks. See [final handoff](docs/KERNELX_FINAL_HANDOFF.md).
