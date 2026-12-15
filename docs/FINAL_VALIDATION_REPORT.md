# Final validation · 15 December 2026

**Release scope** · Single-tab Chromium demonstration, Linux native targets and a static WASM deployment. The Day 9 [decision](RELEASE_READINESS.md) was conditional. No open critical or high-severity defect was identified in that scope. Testing other browser engines, long-running memory soak and a full accessibility review remain outstanding.

## Provenance and environment

The starting point was clean main at [d93ab04](https://github.com/Maddy2437/OS_Simulator/commit/d93ab04067e9c1d5964a1b004415572b56b94015). The audit covered repository history, tracked artifacts, release and QA reports, native and web targets, policies, replay state, UI inputs, tests and workflows. There was no prior deployment branch or tag. The baseline [workflow](https://github.com/Maddy2437/OS_Simulator/actions/runs/49454351088) and local clean rehearsal passed. The [Day 10 validation](https://github.com/Maddy2437/OS_Simulator/actions/runs/49492492260) checked the candidate application on GitHub including live Pages access and a separate sanitizer build. The release job requires both jobs to succeed again on the release commit. Inspect [Actions](https://github.com/Maddy2437/OS_Simulator/actions/workflows/qa.yml) for that SHA.

The local environment reported Debian 13, AMD EPYC 9V74, 9 available processors, MemTotal 10,206,448 KiB. GCC 14.2.0, CMake 3.31.6, Git 2.56.1, Python 3.12.16, Node 24.24.0, npm 11.21.3, Emscripten 4.0.20-git, GoogleTest 1.15.2 sources, Playwright 1.62.0 and headless Chromium 158.0.8127.0. Hosted builds use Ubuntu 24.04.

## Commands and evidence

Two clean source exports were used, first from the baseline commit and then from the staged candidate. Neither inherited build trees or node_modules. Locally the GoogleTest source cache was supplied explicitly. The hosted runner used the default dependency path. See [setup](DEVELOPMENT_SETUP.md) for prerequisites.

```bash
# Local clean export, run at the root of the original working tree
src="$PWD"
mkdir -p ../clean10
git checkout-index -a -f --prefix="$PWD/../clean10/"
cd ../clean10
JOBS=5 bash scripts/ci.sh -DFETCHCONTENT_SOURCE_DIR_GOOGLETEST="$src/build-Debug/_deps/googletest-src"
build-ci/engine/kernelx_tests
build-ci/engine/kernelx_schedule --scenario A --compare
build-ci/engine/kernelx_paging --belady
```

For a fresh checkout without a local cache run `bash scripts/ci.sh`. The [script](../scripts/ci.sh) performs the following checks. Counts are cases rather than the sum of repeat runs.

| Check | Expected and observed | Result |
|---|---|---|
| CMake Release, testing and benchmark targets | Clean native compile and link. Scoped clang-format check on system test and benchmark. | Pass |
| CTest and direct GoogleTest | 205 of 205 across 45 suites, zero failures. CTest 0.51 s on the local candidate. Includes the [five system regressions](INTEGRATION_TESTS.md). | Pass |
| Python scheduling oracle | All 1,200 schedules matched, including times and handoffs. Scenario A mean waits 5.75, 4, 3.5, 7.25, 5.75 and 6.5 ticks. | Pass |
| Paging oracle and CLI | 300 runs and 19,200 reference rows matched. FIFO three/four frames gave 9/10 faults, LRU 10/8 and Optimal 7/6. | Pass |
| Debugger demo | Five experiments passed for capture, backward step, replay, diff and fork. | Pass |
| Hosted Debug instrumentation | [AddressSanitizer, leak checks and UBSan](https://github.com/Maddy2437/OS_Simulator/actions/runs/49492492260/job/152362319631) completed successfully. | Pass |
| npm ci, lint, typecheck | Lockfile install, Biome and TypeScript completed. | Pass |
| npm run wasm, npm test, npm run build | Clean Emscripten target, 26/26 Vitest cases in two files, Vite output and third-party notices. | Pass |
| Binary identity | cmp matched both generated files against dist. The locally staged and clean build directories compared equal. | Pass |
| node scenarios/verify.mjs | All seven results matched expected values and replayed full projections. Each session released its frames. | Pass |
| Playwright smoke.py | 1440×960, 1024×768, 390×844 and 320×690. Keyboard, six page resets, rapid actions, pause, switch, reload and blocked binary fallback. | Pass |
| Playwright scale.py | Production binary hash matched, 12 jobs finished at tick 2399 after 8,436 events. | Pass |
| site.py | Local subdirectory and [public host](DEPLOYMENT.md) passed WASM MIME, simulation, inspection, rewind, hash refresh and console checks. | Pass |
| capture.py | Eleven real production captures including mobile dashboard and focused panels. | Pass |

Additional commands from the source root after production build were `python frontend/tests/capture.py`, `python frontend/tests/site.py` and on the hosted runner `python frontend/tests/site.py https://maddy2437.github.io/OS_Simulator/`. Eleven Mermaid diagrams in the README and docs parsed using Mermaid 11. A targeted Git blob scan for credential patterns found no matches. This is a limited screening check.

The WASM binary was 549,970 bytes. Local candidate, clean build and fetched Pages tree all gave SHA-256 `28acdc807a39dbbbf099badc9b002b9cc8bb5c2e97a523e126dfa9bcfc534b72`. The loader was 57,114 bytes.

## Performance samples

| Workload | Local observation |
|---|---:|
| Native RR, 1,000 jobs, 101,000 events | 24.0351 ms |
| Native 10,000 references, four pages / four frames, 9,996 hits | 3.26674 ms |
| Native 10,000 references, sixteen pages / four frames, 4,998 write-backs | 15.3818 ms |
| Node module import and initialization from pre-read bytes | 7.566 ms |
| Node load and run 117 / 8,436 events | 2.946 / 141.607 ms |
| Chromium local startup to preview | 176.3 ms |
| Chromium 8,436-event run / maximum animation frame gap | 346.1 / 16.734 ms |

Native system and Node run timings are medians of five measured iterations after warm-up. Browser values are individual local observations. Startup, network, worker and rendering boundaries differ. See [benchmark methodology](PERFORMANCE_BENCHMARKS.md) for the previous milestone and snapshot costs. No public-host latency claim is inferred.

## Residual risk

The Emscripten setup action declares Node 20 and was run on Node 24 with a warning. npm emitted environment and install warnings. The browser session is volatile. Full state projections and dense charts can consume substantial resources. See [known limits](KNOWN_LIMITATIONS.md).
