# Scheduling metrics

The measurement interval is **[0, current kernel tick)**, including idle
time before the first arrival. For a completed batch the end is the last
completion tick. At a pause it is the most recent delivered timestamp.
No wall-clock duration enters a scheduling metric.

## Process rows

| Field | Definition and source |
| --- | --- |
| Arrival | Scheduled admission tick from the PCB |
| CPU | Lifetime useful execution from incremental CPU accounting |
| Blocked | Sum of Blocked intervals from the transition history, including an open interval through the observation tick |
| Completion (CT) | Tick of natural or explicit exit |
| Turnaround (TAT) | CT − arrival |
| Waiting (WT) | Time in Ready, including reservations and an open ready interval |
| Response (RT) | First actual dispatch tick − arrival |

For every completed PID, the engine verifies
**TAT = WT + CPU + blocked**. The shortcut WT = TAT − burst is valid
for an uninterrupted image with no blocked time and all its demand executed.
Response ends when the process first gets the CPU. Later waits still count
toward WT. If a program changes via exec, CPU includes both images.

A new, running, ready or blocked PID has no completion or turnaround.
A never-dispatched PID has no response. Killed or rejected jobs retain
observed work but do not count as completed. Arithmetic means of WT, TAT
and RT include only completed processes. Sums use long double and the
reported averages use double. Empty averages are zero.

## CPU and system totals

| Metric | Definition |
| --- | --- |
| Useful CPU | Sum of ProcessExecution lengths, checked against the sum of PCB CPU times |
| Switch time | Sum of ContextSwitch lengths, including any elapsed part of a pending or cancelled switch |
| Idle time | Unoccupied gaps, including time while all remaining work is blocked |
| Elapsed | Useful CPU + switch time + idle time |
| CPU utilization (%) | 100 × useful CPU / elapsed |
| Throughput | Completed processes / elapsed, in jobs per tick |
| Switch count | Completed immediate handoffs reserved for a different PID, including those with zero cost |

Both ratio metrics return zero when elapsed is zero. A free startup, a
dispatch after idle and a same-owner renewal generate dispatch events but
contribute zero switches. An in-progress switch counts only when it completes.
A redirect during a switch does not add a second handoff.

[Chart generation](engine/src/scheduler/GanttChart.cpp) merges saved slices
with ContextSwitchStarted, ContextSwitchCompleted and cancellation events.
It includes the open CPU slice at a pause. Each positive segment has a start,
end and type. Execution identifies its PID. A switch records the source and
original reservation. Idle has no PID. Zero-duration events remain in history.
The measurement code rejects gaps, overlaps and intervals outside the clock.
Use `measure(os, gantt_chart(os))` at a single observation point.

## Worked example

Run `kernelx_schedule --scenario F --algorithm fcfs --switch 1`.
P1 runs during [0,2), blocks during [2,5), waits during [5,14)
and runs again during [14,18). Its wait is 18 − 6 − 3 = **9** ticks.

| PID | Arrival | CPU | Blocked | CT | TAT | WT | RT |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| P1 | 0 | 6 | 3 | 18 | 18 | 9 | 0 |
| P2 | 1 | 4 | 0 | 7 | 6 | 2 | 2 |
| P3 | 3 | 5 | 0 | 13 | 10 | 5 | 5 |

The three averages are WT = 16/3, TAT = 34/3 and RT = 7/3.
The CPU executes 15 ticks and switches for three ticks. Utilization is
83.3333% and throughput is 3/18 jobs per tick. The three blocked ticks
overlap a switch and useful work. Adding them again would overstate elapsed time.
