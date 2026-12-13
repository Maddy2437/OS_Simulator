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
