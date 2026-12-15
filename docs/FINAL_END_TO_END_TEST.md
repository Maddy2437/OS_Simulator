# Final browser acceptance

Run `python3 frontend/tests/acceptance.py` from the repository root after the [production build](DEVELOPMENT_SETUP.md). To test the public site pass `https://maddy2437.github.io/OS_Simulator/` as the single argument. The test opens a Chromium page and follows one session from startup to reset. It uses the same controls as a visitor. No worker response is mocked.

[Browser test](../frontend/tests/acceptance.py) · [Independent module invocation](../scenarios/verify.mjs) · [Hand calculations](FINAL_CORRECTNESS_AUDIT.md)

## Observed journey

| Step | Acceptance rule | Local production observation | Result |
|---|---|---|---|
| Startup | Load WASM, no failed assets or console errors | application/wasm response, Mixed workload at 267 events | Pass |
| Scenario library | Quick guide loads Time travel from zero | Two new processes, both arrival 0, no executed events | Pass |
| Process management | Admit P1 then block it after two ticks, wake four ticks later | P1 ran at 0, blocked at 2 and became ready at 6. At tick 0 the ready queue contained P2. At 3 it was empty with P2 running and P1 blocked. At 6 P1 was ready behind P2. | Pass |
| CPU scheduling | RR quantum 2, cost 1. Validate all eleven intervals, both metric rows, utilization and throughput | 13 CPU ticks and four switches through tick 17. Utilization 76.5%, throughput 0.118, mean wait 6.50 and response 1.50. Zoom in and out worked. | Pass |
| Memory | At tick 3 inspect dirty frame 0, both page tables and TLB. Demand load must invalidate the victim. | P1 and P2 translated byte 42 to 42 and 298. Execute returned PermissionDenied and no PA. Probes left one hit and two misses. At 43 the outgoing P1 line was gone, P2 VPN 1 owned frame 0, invalidations and write-backs were one each. | Pass |
| Inspector | Compare every event row and drill into a filtered event | Six pages, 117 matching positions, insertion IDs, ticks and event types. Filter P1 + DirtyPageWriteBack returned one record. The full JSON matched position 47, sequence 51, tick 4. Opening it selected cursor 47. | Pass |
| Debugger | Save at 42, advance, restore and rerun | At 43 there were three demand faults and one write-back. Restore returned to 42, zero write-backs and the original TLB. The second finish reproduced the process rows, CPU intervals and all 117 ordered records checked above. | Pass |
| Reset and recovery | New scenario must have no prior event rows or saved checkpoint | Reset cleared manual checkpoint 6. Round Robin began empty and ended at 72 events with shell present and reader absent. Reload on Process Explorer restored the fresh preview and renderer row. | Pass |

The initial run records a future before historical tick seeks. The access command at 43 changes memory synchronously. The separate write-back notification appears at 47. Their shared tick does not make their cursors interchangeable.

The event comparison uses an independent instance of the built module to catch projection, ordering and paging errors. The native oracles and hand calculations provide separate checks on engine correctness.

## Additional product checks

[Smoke tests](../frontend/tests/smoke.py) exercise all six routes at 1440×960, 1024×768, 390×844 and 320×690, keyboard selection, invalid quantum, apply, compare, fork, branch return, reset on each page, rapid clicks, navigation during playback, loading and missing binary recovery. The navigation helper now waits for the requested heading. Waiting for any heading could read the preceding page during a hash change.

The [site test](../frontend/tests/site.py) checks subpath and refresh behavior. The [scale test](../frontend/tests/scale.py) checks the loaded binary hash and a 12-job run. Wide charts and tables scroll inside the page. No broken route or inactive primary control was observed. This coverage does not certify every possible button and state combination or screen-reader behavior.

## Exploratory checks

A separate Chromium session checked guide dismissal, speed changes, frame selection, an invalid byte address (65536), six 12-row Belady tables, cache links, beginning/latest, event seek, slider keys and identical snapshots. Adding and removing a process and a reference left the original counts intact. Applying Optimal disabled arbitrary probes and finished at 415 events. Both narrow drawers opened and closed and launched Time travel. Blocking every WASM request produced an error. Removing the block and selecting Reconnect restored the real preview at 267. Blocking just the first request allowed the loader to retry successfully.

Both the [site and acceptance scripts also passed on Pages](PRODUCTION_VERIFICATION.md).
