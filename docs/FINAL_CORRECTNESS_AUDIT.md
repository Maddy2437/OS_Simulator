# Final correctness audit

The [system tests](../engine/tests/system_tests.cpp) provide hand-derived schedules and compare native state after every boundary. The [browser journey](FINAL_END_TO_END_TEST.md) checks rendered values. Run `bash scripts/ci.sh` from the root in the [documented environment](DEVELOPMENT_SETUP.md).

## CPU calculations

Time travel uses one CPU. Both arrivals are zero. P1 requests seven CPU ticks and waits for I/O from 2 through 6. P2 requests six. With quantum 2 and handoff cost 1 the expected and rendered intervals, in order, were

| Interval | Owner or activity |
|---|---|
| [0,2) | P1, then block |
| [2,3) | Switch to P2 |
| [3,5), [5,7) | P2 twice, with no other ready job at 5 |
| [7,8) | Switch to P1 |
| [8,10) | P1 |
| [10,11) | Switch to P2 |
| [11,13) | P2 exits |
| [13,14) | Switch to P1 |
| [14,16), [16,17) | P1 finishes |

| PID | Completion | Turnaround | CPU | Blocked | Waiting | First response |
|---|---:|---:|---:|---:|---:|---:|
| P1 | 17 | 17 | 7 | 4 | 17 − 7 − 4 = 6 | 0 |
| P2 | 13 | 13 | 6 | 0 | 13 − 6 = 7 | 3 |

Turnaround subtracts arrival from exit. Response subtracts arrival from first execution. CPU utilization is 13/17 × 100 = 76.4706%. Throughput is 2/17 = 0.117647 jobs per tick. All four immediate owner changes count. Same-owner continuations are free. Mean waiting is 6.5, turnaround 15 and response 1.5.

The [schedule oracle](../engine/tests/scheduling_oracle.py) matched 1,200 schedules across all six policies. For an additional check on idle periods and ties, the native system test uses three (arrival, burst, priority) triples (2,4,3), (3,2,1), (3,1,2). With unit switching cost FCFS completes at 6, 9, 11, SJF at 6, 11, 8 and SRTF at 12, 8, 5. RR quantum 2 gives 12, 7, 9. Priority gives 6, 9, 11 and preemptive priority 12, 6, 8. The assertions also compare each execution tick, overhead, idle time, waiting, response and throughput.

## Paging, permissions and isolation

With 256-byte pages, divide VA by 256 for VPN and take the remainder for offset. The preview's P2 byte 552 has VPN 2 and offset 40. The page-table PFN 5 gives 5 × 256 + 40 = 1320. At tick 3 in Time travel, VPN 0 belongs to frame 0 for P1 and frame 1 for P2. Thus byte 42 becomes 42 and 298. Execute on the cached read/write page fails without a physical address.

The first two requests for P1 and P2 each miss. P1 then hits its own line. At tick 4 FIFO evicts dirty P1 VPN 0, invalidates its cached translation and reuses frame 0 for P2 VPN 1. The reference at tick 5 reloads P1 into frame 1. Totals are two hits, four misses, four demand faults, two evictions and one write-back. Exit releases the mappings. [TLB tests](../engine/tests/tlb_tests.cpp) and [integration tests](../engine/tests/paging_integration_tests.cpp) cover invalidation, ownership and policy state.

The [paging oracle](../engine/tests/paging_oracle.py) matched 300 runs and 19,200 rows. For the trace 1,2,3,4,1,2,5,1,2,3,4,5, the three- and four-frame results were FIFO 9/10, LRU 10/8 and Optimal 7/6. FIFO hits leave residency order unchanged. The extra frame preserves 1 and 2 on their first return but makes them the next victims. Optimal uses the explicit future trace.

## Full restoration

The [native integration case](../engine/tests/system_tests.cpp) runs a real scheduler with I/O, a one-frame LRU workload and two address spaces. It captures, restores and recaptures at every dispatch, compares the full image with an independent native run, and restores checkpoints at distinct ticks before replay to completion. It compares the final image and full recorded history. [Replay integration](../engine/tests/replay_integration_tests.cpp) adds policy combinations.

[Snapshot equality](../engine/include/debugger/SimulationSnapshot.hpp) covers kernel state, pending heap, sequence, outcomes, next PID, PCBs, ready queue, CPU deadlines, quantum, decisions, slices, memory view, cache sequence, replacement metadata, fault and reference logs. The seven-scenario WASM harness separately checks equality of the complete browser projection after replay.

## Defects reproduced on rc.1 and resolved

| Severity | Root cause | Correction and regression |
|---|---|---|
| P1 · misleading Gantt detail | Switch metadata holds the initial reservation. Under SRTF a shorter arrival can win while the switch is underway. The label named P2 even though P3 ran at tick 4. | Show the dispatched owner and retain the original reservation in the accessible label and detail. [Redirected-switch test](../frontend/tests/views.test.tsx) checks both. |
| P1 · missing branch job | The editor initialized from the original inputs even after a debugger job insertion. Applying that draft could drop the added job. | Include native branch jobs with their arrival, demand and priority. Reinitialize the editor and comparison results when crossing the insertion. [Fork test](../frontend/tests/views.test.tsx) checks P3 at 42, absence at 41 and return at 42. |
| P2 · indistinguishable checkpoints | The web diff omitted event and pending counts. Consecutive same-tick notifications could show no changing row. | Expose both counts from native state. The [same-tick test](../frontend/tests/service.test.ts) compares 43 and 44 and checks the pending count falls by one. |

All three additions failed on the original implementation with 26 existing tests passing. After correction 29/29 passed. The native scheduling and paging algorithms were unchanged.
