# Frontend QA · release candidate

[Playwright smoke](../frontend/tests/smoke.py) drives the production build on loopback at 1440×960, 1024×768, 390×844 and 320×690. Each viewport uses a real compiled module and checks layout width and page errors. Separate sessions test synchronization and missing binary behavior. A [scale check](../frontend/tests/scale.py) covers the largest editor job count. All passed locally.

| View | Evidence | Result |
| --- | --- | --- |
| Dashboard | Mixed workload tick 24, 267 events and 75% CPU utilization. Loading disables Play. Missing WASM produces an alert. Completion and reset displayed. | Pass |
| Process Explorer | Select P2 worker, inspect execution and transitions, then replace a live workload with a single process and verify the old row disappears. | Pass |
| CPU Scheduling | Reject zero quantum, apply a valid edit, compare all six, verify exact segment labels, idle and switch data. Custom run ends at tick 19. | Pass |
| Memory Explorer | Inspect P1 dirty frame, page rights, cached success, denied execute, TLB outcomes, replacement and Belady counts. | Pass |
| Event Inspector | Filter by PID, event type and time, reverse order, inspect dirty write-back and open the corresponding historical state. Reset clears prior rows. | Pass |
| Debugger | Seek by time, step 42 → 43 → 42, checkpoint, compare, restore, fork to tick 23, return to main at 117. | Pass |

## Synchronization

The new test resets from every page, checks that 20 same-turn clicks admit one step, navigates while playing, pauses, resumes, replaces an active scenario and reloads. Store actions serialize through the service. Revision checks discard superseded mutations. Failed commands resynchronize with the native state. One overlapping step plus invalid seek test checks that both engine and workspace finish at 268. Probes and comparisons invalidate stale replies after edits or unmount.

The 26 Vitest cases comprise 13 compiled-module service cases and 13 component/store cases. The latter include controlled promise ordering for the delayed-response regressions. TypeScript strict checking and the configured Biome lint pass. Tested PID lookup and structured filters are the available event search controls. There is no general free-text search. Browser refresh intentionally starts a new session.

## Scope

The long workload checks 8,436 events, a paged 20-row window, 2,399 rendered Gantt segments, debugger visits and reset. [Measurements](PERFORMANCE_BENCHMARKS.md) include timings under load. No claim is made about every browser, every input permutation, visual pixel equivalence, full keyboard or assistive technology coverage, a million visible rows or long-term retention. Use the [test guide](FRONTEND_TESTING.md) to reproduce.
