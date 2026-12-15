# KERNELX · final project report

15 December 2026 · Release candidate v0.9.0-rc.2 · [Final handoff and browser coverage](KERNELX_FINAL_HANDOFF.md)

## 1. Executive summary

KERNELX is an educational operating-system simulator. It puts CPU choices, memory references and debugger history on the same virtual clock. A student can move from an aggregate metric to a particular process transition, then rewind and inspect the page and cache state that produced an outcome. [Run the simulator](https://maddy2437.github.io/OS_Simulator/).

## 2. Project objectives

The project set out to connect native simulation, interactive visualization and reproducible experiments. The event model, six scheduling policies, memory subsystem, debugger and browser workspace operate together for bounded workloads. The browser exposes a subset of the native API. General hardware emulation, real processes and persistent machine images are outside the model.

## 3. Architecture

A C++20 library owns event dispatch, process state, accounting, memory and snapshots. Native executables exercise it directly. Emscripten builds the same library with an Embind adapter. A module worker processes typed requests from the TypeScript service. Zustand coordinates a single confirmed cursor across six React views. See [architecture diagrams](ARCHITECTURE.md) and [implementation decisions](TECHNICAL_DECISIONS.md).

## 4. Final implementation matrix

Complete means verified in the stated educational scope. Additional rows make the boundaries explicit.

| Feature | Status | Evidence |
|---|---|---|
| Event-driven simulation | Complete | [Kernel tests](../engine/tests/kernel_tests.cpp) and [queue cancellation](../engine/tests/cancellation_tests.cpp) |
| Process management | Complete | [Manager tests](../engine/tests/process_manager_tests.cpp) and [native operations](../engine/tests/process_operations_tests.cpp) |
| CPU scheduling | Complete | [Six-policy integration](../engine/tests/scheduling_integration_tests.cpp) and 1,200 independent schedule matches |
| Virtual memory | Complete | [Translation tests](../engine/tests/memory_translation_tests.cpp), cleanup and isolated P2 probe |
| TLB | Complete | [Cache tests](../engine/tests/tlb_tests.cpp), invalidation and shared-VPN ownership checks |
| Page replacement | Complete | [Independent oracle](../engine/tests/paging_oracle.py), 19,200 matching rows and [Belady results](DEMO_GUIDE.md) |
| Time-travel debugger | Complete | [System tests](../engine/tests/system_tests.cpp) and [replay tests](../engine/tests/replay_integration_tests.cpp) |
| WASM integration | Complete | [Real-module runner](../scenarios/verify.mjs), clean binary comparison and public workflow |
| React frontend | Complete | Six views in Chromium, [browser tests](../frontend/tests/smoke.py) and [captures](assets/screenshots) |
| Deployment | Complete | [Pages](https://maddy2437.github.io/OS_Simulator/) and [hosted verification](https://github.com/Maddy2437/OS_Simulator/actions/runs/49571955749/job/152639602879) |
| Browser parity with native process and memory commands | Partial | The editor exposes one I/O plan per job, timed references and job forks. See [limits](KNOWN_LIMITATIONS.md). |
| Persistent sessions and physical disk simulation | Missing | No session archive, program byte storage or backing disk |
| Other browser engines and long-duration soak | Unverified | Only the documented Chromium scenarios and stress runs were measured |

## 5. Engineering highlights

All subsystems share a single event order. At an RR boundary a new arrival can precede the expiring owner without a separate timer loop. A TLB hit updates the underlying entry flags, while replacement invalidates that translation before frame reuse. The debugger reconstructs those links inside a new owner. Replay re-executes requests rather than applying their notification events a second time.

## 6. Testing and validation

All 205 native tests across 45 suites and 29 Vitest cases passed. Scheduling and paging oracles matched the expected results. Seven production presets replayed to equal final projections. The hosted job ran sanitizers and browser checks including the deployed site. The [validation report](FINAL_VALIDATION_REPORT.md) distinguishes fresh local runs, hosted checks and earlier evidence.

## 7. Performance

A native RR workload of 1,000 jobs and 101,000 events took a median 23.159 ms. A local production Chromium run of 8,436 events took 350.3 ms. The native test uses one warm-up and five timed iterations. The browser result includes UI work in a single run. Earlier [debugger measurements](PERFORMANCE_BENCHMARKS.md) for 100,000 events with checkpoint interval 50 estimated 29,455,313 bytes of checkpoint storage. Capturing all active state is still costly for large traces.

## 8. Deployment

GitHub Pages serves static files from the same repository's gh-pages branch. The [deployment record](PRODUCTION_VERIFICATION.md) documents the exact deployment revision, artifact layout, MIME checks, hash navigation, updates and rollback. The release workflow verifies a ZIP checksum before publishing and checks the tag target. The [workflow run list](https://github.com/Maddy2437/OS_Simulator/actions/workflows/qa.yml) is authoritative for publication status.

## 9. Limitations

All sessions are memory-resident. A reload loses the history. Timing represents simulated ticks and zero-latency fault service. There is one simulated CPU. Optimal requires the full reference trace. The editor accepts up to 12 jobs and 100 references. Dense timelines and full state projections can slow rendering. Static hosting does not extend test coverage to other browsers.

## 10. Future improvements

Prioritize Firefox and WebKit checks, assistive technology testing and long-session profiling. Measure the cost of transferring page tables and CPU segments separately before adding incremental projections. A versioned workload format could let students exchange experiments without serializing internal pointers.

## 11. Conclusion

The most useful validation was reproducing a dirty eviction after restoring a checkpoint. It exercises ownership, permissions, cache invalidation, event order and history together. That evidence supports a public educational prerelease. Wider compatibility and persistence remain separate engineering work.
