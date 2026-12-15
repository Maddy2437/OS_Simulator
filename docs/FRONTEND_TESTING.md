# Frontend testing

Activate Emscripten as described in [the build guide](WASM_INTEGRATION.md).
From the repository root run

```bash
cd frontend
npm ci
npm run typecheck
npm test
npm run build
cd ..
python3 -m venv .venv
. .venv/bin/activate
python -m pip install playwright==1.62.0
python -m playwright install chromium
python frontend/tests/smoke.py
python frontend/tests/site.py
python frontend/tests/acceptance.py
```

When a Chromium executable is already available, export `CHROMIUM_PATH`
as its absolute path and skip the browser download. The test server uses
an ephemeral loopback port and the production `dist` directory.

See [final verification](FINAL_VALIDATION_REPORT.md) for the 29 tests and [browser journey](FINAL_END_TO_END_TEST.md) for checkpoint recovery.

## Day 9 validation

Run `npm run lint`, `node tests/bench.mjs` and `python3 tests/scale.py` in
frontend after the production build. The [updated QA record](FRONTEND_QA.md)
covers 26 tests and additional browser journeys. The [current measurements](PERFORMANCE_BENCHMARKS.md)
supersede the historical sample below.

## Coverage and Day 8 observations

- [11 service tests](../frontend/tests/service.test.ts) use the compiled
  module on Node with the typed service. The test transport calls the real
  Embind session directly. The suite visits every event in seven scenarios
  under each replacement policy. It tests independent comparisons, probes,
  invalid configuration, branch preservation, pause, reset, overlapping
  requests and a workload spanning multiple 512-event batches.
- [10 component tests](../frontend/tests/views.test.tsx) use React Testing
  Library and jsdom with an engine-generated state. They check navigation,
  selection, configuration errors, trace ordering, chart proportions,
  memory, event filters, debugger inputs, offline and capability states.
- [Playwright](../frontend/tests/smoke.py) starts the actual module worker,
  checks a single successful WASM response per session and exercises all
  six views at 1440×960, 1024×768, 390×844 and 320×690. It also blocks the
  binary in a separate test and verifies error reporting and disabled Play.
- Production and clean-export builds passed all 21 Vitest cases and all
  five browser checks. Native regression commands and the 200 GoogleTests
  are in [TESTING.md](../TESTING.md).

The debugger test checks the actual dirty eviction at positions 42 and 43,
restores both images and requires the replayed state and every recorded event
to match the original. Additional manual checkpoints are intentionally retained.
The branch reaches 134 events at tick 23. A custom trace tests idle time,
permission failure and switch overhead. The independent FIFO experiment
returns 9 then 10 faults as capacity increases from 3 to 4.

## Earlier browser performance sample

The production module was 548,594 bytes plus 56,948 bytes of JS glue.
Vite reported 287.19 kB for the application JS and 90.67 kB gzipped.
The worker and engine files are separate. A clean build produced identical
static assets in this environment.

Five loopback reloads in headless Chromium 158 at 1280×850 reached the
opening event 267 in 164, 147, 151, 162 and 158 ms. From the double-arrow
click to the rendered final event 415 took 37, 42, 36, 47 and 44 ms.
Medians were 158 ms and 42 ms respectively. These are local browser
observations with warm caches, including rendering and observation delays.
They do not measure remote delivery or set a performance guarantee.
