# KERNELX QA report · 15 December 2026

Day 8 passed its existing suite. Targeted tests found two scheduler bugs, malformed WASM input handling and asynchronous state errors. The [audit](PROJECT_HEALTH_AUDIT.md) gives priorities and remedies. Tested release code [d30459a](https://github.com/Maddy2437/OS_Simulator/commit/d30459ad71db12734c593b28c48908e462e26494) is the common code tree for the subsequent CI and documentation revisions.

## Verification ledger

| Case | Expected | Observed | Status |
| --- | --- | --- | --- |
| Kernel ordering and reset | Earlier sequence wins equal ticks. Past event rejected. Pause finishes current handler. | Lifecycle, Execution, Determinism and Queue assertions passed. Million-event independent sorted log matched. | Pass |
| Process ownership | Legal edges, one owner, no duplicate Ready, waiting parent wakes | Process suites passed. Two external I/O waits yielded CPU 4, idle 5, finish 9. | Pass |
| Late urgent arrival | Dispatch urgent at 3, slow at 6 | Previously slow ran at 3. Now urgent runs [3,4), two paid handoffs, finish 14. | Pass |
| Exact RR timer | Owner cannot exec before pending expiry | Previously replaced program. Now rejected, P2 starts at 2, finish 5. | Pass |
| Six CPU schedules | Hand-derived intervals and completion/wait/response triples | All [six rows](INTEGRATION_TESTS.md) match. 1,200 Python-oracle comparisons match. | Pass |
| Virtual translation | VA 554 → VPN 2, offset 42, PFN 5, PA 1,322 | Exact mapping and flags pass with exhaustive offset checks, invalid ranges and exhaustion. | Pass |
| Permissions and teardown | Deny unauthorized write/execute, flush revoked mappings and preserve peers | MemoryFaults, PagingAccess and PagingLifecycle passed. No physical address on denied probe. | Pass |
| Belady trace | FIFO 9 then 10, LRU 10 then 8, Optimal 7 then 6 | CLI returned those fault counts for 3 and 4 frames. 300 independent runs matched all 19,200 reference rows. | Pass |
| Isolation under pressure | One-frame alternation removes old PID tag | 3 faults, 1 hit, 2 evictions, 1 write-back, 0 occupied at exit. | Pass |
| Full debugger replay | Identical state, Gantt and history | 95 events replayed to event 117, tick 17. Four faults, two hits, four misses. Fork reached 134 at tick 23. | Pass |
| Malformed load | Structured failure, unchanged session | Five invalid shapes give INVALID_INPUT and preserve the full view. | Pass |
| Overlapping updates | No stale result after edit or rejected seek | Late probe and diff hidden. Rejected seek recovered position 268. | Pass |
| Production browser | All pages, reset, loading, failure, branch and reload | Four viewport journeys, synchronization and blocked-WASM checks passed. | Pass |
| Long browser trace | All events and CPU segments retained | 8,436 events, 2,399 segments, 20 visible event rows and reset to 0. Binary hash matched. | Pass |
| Native stress | Ordered events, exact cyclic PID assignments, translation offsets and write-backs | 1M kernel deliveries, 101K scheduling events and 3 × 10K memory references passed. | Pass |

## Counts and tooling

- Debug and clean Release each passed 205 GoogleTests in 45 suites, zero failed. The 200 inherited cases cover kernel (40), process (37), scheduling (34), virtual memory (32), paging (29) and debugger (28). Five new System cases include combined scenarios. The 205 count includes those five.
- ASan and UBSan with leak checks disabled passed all 205 without a diagnostic. A separate local leak-enabled run passed the assertions but exited 1 during LeakSanitizer teardown under tracing. See [hosted checks](RELEASE_READINESS.md).
- The configured Biome check covered 24 files. Strict TypeScript and production build passed. 26 Vitest cases passed with zero failures. Browser and oracle outcomes are separate from unit counts.
- [Hosted validation](https://github.com/Maddy2437/OS_Simulator/actions/runs/49453423838) completed successfully including both oracles, WASM, 205 native tests, 26 frontend tests, viewport checks, synchronization, load failure and scale checks. The [CI script](../scripts/ci.sh) also passed from a clean local export. Early harness failures were corrected by awaiting the chart, checking the actual tick/event distinction, scoping the status badge and holding the WASM request inside its route handler. No product assertion was skipped.

## Dependency and source review

`npm audit --json` returned zero reported vulnerabilities across 235 dependencies. The result describes this registry response and lockfile. It does not establish the absence of vulnerabilities. Native GoogleTest fallback uses a SHA-256 checked archive. Biome is invoked by exact CLI version. CI fetches tools and npm dependencies during installation. Fonts and simulation artifacts are local in production. No added runtime dependency or hosted simulator is needed.

Inspected production sources for HTML injection, dynamic evaluation, network requests, static result substitutes and test imports. The only source URL matches were the repository link and SVG namespace. Screened tracked content and all blobs reachable from the original main history for common GitHub, cloud and API token patterns, assignment secrets and private keys. No matching secrets were found. Pattern checks cannot rule out arbitrary credentials.

npm warned about the esbuild installation script and the local proxy setting. Initial hosted Actions logs reported Node runtime migration and dependency deprecations. Official setup and checkout actions subsequently moved to pinned v6 revisions. The SDK action remains pinned to its tested v14 revision. See [limitations](KNOWN_LIMITATIONS.md).
