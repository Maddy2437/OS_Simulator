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
