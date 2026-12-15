# Release candidate measurements

See the [baseline and environment](PERFORMANCE_BASELINE.md). Candidate code revision [d30459a](https://github.com/Maddy2437/OS_Simulator/commit/d30459ad71db12734c593b28c48908e462e26494). These observations are local. No latency target or cross-machine guarantee is implied.

## Reproduction

After `bash scripts/ci.sh`, run these sequentially on an otherwise quiet machine.

```bash
./build-ci/engine/kernelx_benchmark
./build-ci/engine/kernelx_schedule_benchmark
./build-ci/engine/kernelx_system_benchmark
./build-ci/engine/kernelx_debugger_benchmark
cd frontend
node tests/bench.mjs
python3 tests/scale.py
```

## Event kernel

Median of five measured runs following warmup. Insertion, pop and engine drain are separate experiments. Every event's timestamp, sequence, delivery outcome and position are checked against independently sorted expectations. No failures. Peak child RSS 112,640 KiB.

| Events | Insert ms | Pop ms | Run ms | Events/s | Baseline events/s |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 1,000 | 0.030 | 0.038 | 0.054 | 18,639,329 | 10,559,439 |
| 10,000 | 0.478 | 0.809 | 1.068 | 9,360,447 | 8,624,169 |
| 100,000 | 4.943 | 11.330 | 14.041 | 7,122,031 | 6,896,538 |
| 1,000,000 | 54.668 | 201.471 | 277.343 | 3,605,647 | 4,046,620 |

The million-event median was slower than baseline (247.120 ms). Candidate runs ranged from 267.159 to 467.109 ms. The new pending-event lookup is only called on the process path. This benchmark does not enter it. Shared-host variability limits attribution.

## Scheduling and memory pressure

Native schedule medians in ms, five trials with full result equality, quantum 2 and switch cost 1. Peak child RSS 8,064 KiB.

| Jobs | FCFS | SJF | SRTF | RR | Priority | Preemptive priority |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 100 | 0.188 | 0.202 | 0.226 | 0.342 | 0.216 | 0.260 |
| 1,000 | 2.409 | 8.806 | 14.504 | 5.138 | 9.215 | 15.212 |

The system benchmark warms once, then takes five samples. It checks each segment for duration, alternating switch and execution, and exact cyclic PID order. All jobs arrive at tick zero. RR quantum and switch cost are both one. Peak child RSS across system workloads was 35,084 KiB.

| Jobs | Burst | Events | Segments | Median ms |
| ---: | ---: | ---: | ---: | ---: |
| 5 | 1 | 50 | 9 | 0.006 |
| 100 | 14 | 10,100 | 2,799 | 1.233 |
| 1,000 | 14 | 101,000 | 27,999 | 23.336 |

10,000 sequential references wrap over the specified pages. Even indices write, odd indices read. Each checks the physical address at offset 255. Four TLB slots, LRU paging. Timing includes translation, replacement and notification insertion. The subsequent event drain and exit cleanup are checked outside timing.

| Pages / frames | TLB hits | Misses | Faults | Write-backs | Median ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| 4 / 4 | 9,996 | 4 | 4 | 0 | 3.414 |
| 16 / 16 | 0 | 10,000 | 16 | 0 | 6.086 |
| 16 / 4 | 0 | 10,000 | 10,000 | 4,998 | 14.835 |

## Debugger

Two long RR jobs with timed reads and writes. Five-sample medians in microseconds except the single full replay in milliseconds. Restoring and replaying suffixes and the full run must reproduce the saved state. Retained bytes are model estimates from the snapshot store. Peak child RSS for this executable was 205,212 KiB.

| Events | Interval | Retained bytes | Capture µs | Checkpoint µs | Restore µs | Suffix µs | Diff µs | Replay ms |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1K | 50 | 215,889 | 13.71 | 1.82 | 44.74 | 7.38 | 9.57 | 0.13 |
| 10K | 50 | 2,410,093 | 111.65 | 2.57 | 406.51 | 11.17 | 89.04 | 1.22 |
| 100K | 10 | 116,499,709 | 1,595.12 | 3.95 | 7,295.03 | 89.62 | 1,395.69 | 16.93 |
| 100K | 50 | 29,455,313 | 1,378.82 | 3.60 | 5,168.51 | 103.64 | 1,336.80 | 14.83 |
| 100K | 100 | 18,448,501 | 1,645.33 | 3.44 | 5,293.61 | 111.99 | 1,824.79 | 13.33 |

Shorter intervals store more state. Suffix timings exclude restoration and cover interval minus one events. A checkpoint at an already saved position shares history blocks. Standalone capture materializes its own image. The million-event experiment covers kernel dispatch only. Dense debugger checkpoints were limited to 100K because of the measured storage growth.

## Browser optimization

The scale harness applies 12 jobs of 100 ticks, quantum 1, switch cost 1. It verifies 2,399 ticks, 8,436 events, 20 event rows on screen, 2,399 CPU chart segments and reset. A paired rerun used the same harness against the baseline dist then candidate dist. The original SVG created one DOM node per event. Two paths now draw the same coordinates for past and future events and retain separate checkpoint markers. The range control still addresses individual events.

| Measurement | Day 8 rerun | Candidate |
| --- | ---: | ---: |
| Debugger SVG path count | 8,774 | 340 |
| Three debugger visits, ms | 116.0 / 103.0 / 145.7 | 49.1 / 37.3 / 35.1 |
| Median navigation, ms | 116.0 | 37.3 |
| Browser first view including checks, ms | 190.0 | 258.1 |
| Event Inspector run including automation, ms | 825.7 | 344.5 |
| Maximum observed frame gap during run, ms | 16.8 | 16.8 |
| Node module import + initialization, ms | 7.231 | 8.510 |
| Node 117 events, ms | 10.057 | 1.958 |
| Node 8,436 events, ms | 145.051 | 139.585 |

Navigation measures a hash change through the frame after mounting the rail. The 67.8% lower median is specific to this sample. Rendering still builds a linear path string. No event records were dropped. Node uses one warmup and five measured loads plus batched advances including view construction. JSON size was measured separately. The full large view stayed at 2,430,604 bytes. The worker uses structured cloning and incremental event rows.

The clean CI check under concurrent native compilation recorded an 855.8 ms browser run and a 66.6 ms frame gap. These variations and the slower paired startup argue against treating a single run as proof of general responsiveness. This change specifically targets debugger navigation. No JS heap, GPU memory, sustained soak or remote-network measurement was made.
