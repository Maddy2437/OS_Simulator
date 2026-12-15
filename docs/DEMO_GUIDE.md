# Seven reproducible experiments

Open **Quick guide** and choose a preset. This creates a fresh session at position zero and discards branches. A fresh browser load instead previews Mixed workload through tick 24. **Run to completion** drains the queue. Inspect the live tables before exit or seek back to see resident pages.

The [source inputs](../frontend/src/pages/scenarios.ts) and [executable checks](../scenarios/verify.mjs) share one definition. From the repository root after the production build, run `node scenarios/verify.mjs`. Each run saves a checkpoint, drains the real WASM engine, restores the checkpoint and compares the full final projection after replay. The last column below counts demand faults.

| Preset | Events | End tick | CPU ticks | Switches | TLB hits / misses | Faults |
|---|---:|---:|---:|---:|---:|---:|
| Process lifecycle | 40 | 18 | 15 | 3 | 0 / 0 | 0 |
| Scheduling comparison | 40 | 18 | 18 | 3 | 0 / 0 | 0 |
| Round Robin | 72 | 15 | 15 | 8 | 0 / 0 | 0 |
| Page faults | 98 | 9 | 9 | 0 | 2 / 4 | 4 |
| Page replacement | 183 | 15 | 15 | 0 | 3 / 9 | 9 |
| Time travel | 117 | 17 | 13 | 4 | 2 / 4 | 4 |
| Mixed workload | 415 | 64 | 47 | 17 | 7 / 23 | 17 |

## 1 · Process lifecycle

FCFS, one tick per handoff. Reader, worker and writer arrive at 0, 1 and 3 with CPU demand 6, 4 and 5. Run, open **Process Explorer**, select P1 and read its transitions. Expect I/O to let another job run. P1 became ready and ran at 0, blocked at 2 for three ticks, rejoined Ready at 5, resumed at 14 and exited at 18. Waking and dispatch are distinct events.

## 2 · Compare scheduling decisions

Choose **Scheduling comparison**, run SJF, open **CPU Scheduling** and click **Compare algorithms**. Use the same four jobs with (arrival, demand, priority) of (0,5,3), (1,3,1), (2,8,2) and (3,2,4), zero switch cost and quantum 2. Expect SJF to finish P1 before selecting P4. To inspect each Gantt, change the policy, apply and run again. Observed means in ticks follow.

| Policy | Waiting | Turnaround | Response | Utilization |
|---|---:|---:|---:|---:|
| FCFS | 5.75 | 10.25 | 5.75 | 100% |
| SJF | 4 | 8.5 | 4 | 100% |
| SRTF | 3.5 | 8 | 2.25 | 100% |
| RR | 7.25 | 11.75 | 2 | 100% |
| Priority | 5.75 | 10.25 | 5.75 | 100% |
| Preemptive priority | 6.5 | 11 | 3.75 | 100% |

Here RR gives the fastest mean first response while SRTF minimizes average waiting among these six runs.

## 3 · Round Robin at a timer boundary

The three jobs arrive at ticks 0, 1, 2 with demand 7, 5, 3. Step through tick 2 in **Event Inspector** and watch P1 return behind the new arrivals. With quantum 2 and cost 0, the timeline was P1, P2, P3, P1, P2, P3, P1, P2, P1. Eight handoffs consumed zero ticks. For a visible cost, compare the hatched intervals in the [mixed timeline](assets/screenshots/gantt-chart.png).

## 4 · Translation and protection

**Page faults** runs one reader for nine ticks with two frames, four cache lines and FIFO. In **Memory Explorer** follow the reference table. VA 554 splits into VPN 2 and offset 42. Expect the next byte to hit the same cached page. The six physical results were 42, 43, 298, denied, 70 and 298. A write to VA 42 dirtied VPN 0. Execute on the same page was denied. One dirty victim required a write-back. Four demand faults exclude the protection failure.

## 5 · FIFO under pressure

Run **Page replacement**, then **Memory Explorer → Compare Belady trace**. Inspect the frames before and after each request for pages 1, 2, 3, 4, 1, 2, 5, 1, 2, 3, 4, 5. The active run uses FIFO, three frames and four TLB lines. Expect the fourth distinct page to force replacement. The independent three/four frame results were FIFO 9/10, LRU 10/8 and Optimal 7/6 faults. With four frames FIFO retains 1 and 2 on their first return, so those hits leave them oldest. The later loads evict them before they are needed again. More space changes FIFO order enough to increase faults.

## 6 · Rewind a dirty eviction

**Time travel** starts two jobs at zero under RR with quantum 2, switch cost 1, two frames and two TLB entries. P1 blocks after two ticks for four ticks. Finish, open **Debugger**, seek tick 3 and create a checkpoint. The observed cursor was 42. Inspect dirty frame 0 for P1. Step to event 43 and back. The write-back counter changes from 0 to 1 and back to 0. Restore the checkpoint and finish again. The verified end is event 117 at tick 17. For a counterfactual, restore again and choose **Fork with job**. With defaults the new branch ends at 134 events and tick 23. Select main to recover its original tip.

## 7 · Follow one request through the system

Reload for **Mixed workload**. Five jobs share one core with RR quantum 3, switch cost 1, two planned I/O waits, 30 timed requests, 32 frames, LRU and eight TLB lines. At event 267, tick 24, P2 runs while P5 is blocked. Useful CPU was 18/24 ticks. Create a checkpoint. In **Memory Explorer** select P2 and translate byte 552 as a read. The probe on a temporary copy uses VPN 2, offset 40 and PFN 5 to obtain 1320. Filter **Event Inspector** by MemoryAccess to inspect the actual requests. Finish, restore and repeat. The run reproduced 415 events at tick 64 and released every frame. Timed accesses are independent inputs and faults do not add disk latency.
