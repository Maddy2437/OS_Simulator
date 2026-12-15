# WebAssembly validation

## What was exercised

The [Embind session](../bindings/wasm/Session.cpp) owns a C++ debugger. The worker imports `engine/kernelx.mjs` relative to the document base, initializes one module and sends numbered detached results. The TypeScript service serializes mutations, verifies protocol version 1 and checks append offsets. A branch switch, full state query or reload replaces the history. Node tests dispose sessions explicitly with `delete()`. The browser worker lives until the tab reloads or closes.

| Check | Evidence and outcome |
| --- | --- |
| Initialize and create | Empty session reports INVALID_INPUT for advance. Capabilities advertise six CPU policies. Passed. |
| Load, step, complete | Time travel starts at 0. The first record is ProcessCreated, sequence 1, P1 at tick 0. Completion is position 117, tick 17, no pending events, four faults, two hits and four misses. Passed. |
| Inspect and rewind | Read PCBs, transitions, queue, ready owner, segments, references and history. Tick 3 seeks to 42. A single native step causes a dirty eviction. Undo and replay preserve values. Passed. |
| Reset and change input | Service reset clears events. Browser switches from active Time travel to Page faults. It ends with P1 reader alone at tick 9. A fresh module starts empty while the first still exists. Passed. |
| Bad inputs | Undefined and null scenarios, a null job, an object in place of accesses and a null reference return INVALID_INPUT. The previous view is unchanged after every error. Passed. |
| Load failure and reload | Playwright holds a real request to inspect loading, aborts the binary in another context to check the offline alert, and verifies refresh starts the default workload. Passed. |
| Large results | 12 jobs, 8,436 ordered events in batches up to 512. Assert append offsets, final time 2,399, empty memory and 2,430,604 bytes in a full JSON view. Passed. |

## Artifact verification

`npm run wasm` compiled Release C++ with Emscripten 4.0.20. `npm run build` reran the build hook. The clean production directory matched the working build. The engine binary is 549,970 bytes, ES glue 57,114 bytes, worker 328 bytes, application JS 287,695 bytes, CSS 20,551 bytes. The complete local distribution is 992,561 bytes.

The [CI script](../scripts/ci.sh) checks both engine artifacts with cmp. The [browser scale probe](../frontend/tests/scale.py) compares the response SHA-256 with the binary from that distribution. Inspection of the emitted worker confirmed a dynamic import, Session construction and native request dispatch. Production source has no mock engine, fabricated output series, remote simulation service or JS-only simulator. Presets are inputs. Isolated React tests control completion order of inspection requests. The complete browser test uses the production worker.

Run `npm ci`, `npm test`, `npm run build`, `node tests/bench.mjs`, `python3 tests/smoke.py` and `python3 tests/scale.py` from frontend with the [SDK](WASM_INTEGRATION.md) and Chromium installed. The JSON size is a serialization proxy. Browser worker messages use structured cloning. Public hosting, network caching policies and sustained JS heap behavior were outside this run.
