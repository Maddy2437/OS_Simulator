# Engine design

## One logical CPU

[SimulationEngine](../engine/src/core) owns the ordered queue and dispatch lifecycle. The process manager registers handlers, advances burst accounting at event boundaries and owns the only ready queue. [ISchedulingPolicy](../engine/src/scheduler/SchedulingPolicy.cpp) supplies ranking, preemption eligibility and an optional quantum. Scheduler records the actual rank, tie and alternative when making decisions. The process manager applies the change.

FCFS and RR take the front. SJF chooses the shortest next burst, including the split at a planned block. SRTF compares remaining current bursts. Both priority variants prefer smaller numbers. Stable ready order breaks ties. No aging or multicore scheduling is modeled.

For a finished job, turnaround is exit tick minus arrival. Waiting is turnaround less actual CPU and blocked time. Response is first execution minus arrival. From tick zero to the observation tick, useful utilization is 100 × executed ticks / elapsed ticks. Throughput is exits / elapsed ticks. Switch and idle spans consume elapsed time. See [metrics and unfinished jobs](../SCHEDULING_METRICS.md). The Gantt is derived from execution slices and switch history.

## Address decomposition

```mermaid
flowchart TD
  A["Timed request or native access"] --> V["Divide byte address by page size for VPN and remainder"]
  V --> S{"Space exists and byte in bounds?"}
  S -->|No| F["Return failure without physical address"]
  S -->|Yes| L["Resolve process and VPN via cache or page table"]
  L --> P{"Resident and permitted?"}
  P -->|No| E["Classify fault before deciding on a load"]
  P -->|Yes| R["Check frame owner and compute PFN × size + remainder"]
  R --> U["Mark referenced and mark dirty on write"]
```

The [translator](../engine/src/memory/AddressTranslator.cpp) retains the split even in diagnostics. It checks the process limit before indexing. P2 byte 552 in the preview gives VPN 2, offset 40 and PFN 5, hence byte 1320. A different process can own a different mapping for VPN 2.

## TLB hit and miss

```mermaid
flowchart TD
  A["Valid address"] --> T{"Tagged lookup enabled?"}
  T -->|Bypass| P["Look up private page table"]
  T -->|Yes| H{"PID and VPN hit?"}
  H -->|Yes| C["Refresh cache age and use line permissions"]
  H -->|No| P
  C --> V["Check access and resolve physical owner"]
  P -->|Resident| V
  P -->|Absent| D["Check mapping and demand eligibility"]
  V -->|Success on miss| I["Insert line and evict least recent if over capacity"]
  V -->|Denied| X["Protection failure"]
```

A cache hit can still be denied. Each line links to live entry metadata, so a cached write updates the authoritative dirty bit. Unmapping, permission changes and process exit invalidate affected translations. Cache replacement only drops a translation. A miss on a resident page does not require a page load.

## Page fault and replacement

```mermaid
flowchart TD
  A{"Permitted nonresident reservation in demand mode?"} -->|No| X["Report failure without allocating"]
  A -->|Yes| F["Publish demand fault"]
  F --> B{"Free frame?"}
  B -->|Yes| L["Map reserved page and record load"]
  B -->|No| P{"Eligible victim?"}
  P -->|No| E["Report exhaustion or no eligible victim"]
  P -->|Yes| D{"Dirty?"}
  D -->|Yes| W["Record write-back"]
  W --> U["Unmap and invalidate victim"]
  D -->|No| U
  U --> R["Record eviction and reuse exact PFN"]
  R --> L
  L --> T["Retry translation without a second TLB lookup"]
  T --> S["Update policy, cache and reference history"]
```

[Fault handling](../engine/src/memory/PageFaultHandler.cpp) only loads reserved pages. The allocator tracks sparse ownership and selects the lowest free frame for ordinary allocations. [Victim selection](../engine/src/memory/PageReplacement.cpp) scans eligible owners in frame order. FIFO uses load sequence, LRU uses touch sequence, Optimal looks up the next occurrence in an explicit trace. No future use wins and ties favor lower frame IDs. Optimal rejects a mismatched sequence. Physical memory models ownership and flags without storing bytes. See [the trace experiment](DEMO_GUIDE.md) for an observed FIFO anomaly.
