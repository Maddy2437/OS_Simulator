# TLB, demand paging and replacement

## Run a comparison

Build with the [native instructions](README.md). These commands use the same
C++ memory manager as the process and scheduling demos.

```bash
./build/engine/kernelx_paging --demo
./build/engine/kernelx_paging --belady
./build/engine/kernelx_paging --trace 1,2,1,3,1,2 --frames 2 --tlb 1 --policy all
./build/engine/kernelx_paging --file engine/examples/isolation.trace --frames 2 --tlb 4 --policy fifo
```

The CLI uses 256-byte pages, 16-bit addresses, three frames and four TLB
slots for custom inputs. Use 1–256 frames, a nonnegative TLB capacity and
`all`, `fifo`, `lru` or `optimal`. Zero slots bypass the cache. The two
built-in demonstrations use their own frame counts. Page lists represent
reads by P1 at offset zero.

The [file example](engine/examples/isolation.trace) uses decimal fields
`sequence PID virtual_byte_address operation` separated by whitespace.
Sequences start at one and increase by one. The set of PIDs must cover
1 through N, in any access order. Operations are R, W and X. Blank lines
are ignored. The loader checks syntax and the runner checks address bounds
before creating processes. The first three rows illustrate isolation.

```text
1 1 554 R
2 2 554 R
3 1 555 W
```

Each [experiment](engine/src/memory/PagingExperiment.cpp) starts a fresh
ProcessManager with empty frames and cache. All referenced virtual pages
are reserved with read, write and execute permission. The only difference
between comparison runs is the replacement policy. A kernel timer pauses
at each reference's sequence number. These are administrative memory
requests for the named live process, independent of CPU dispatch. A final
same-tick pause drains notices before any process finishes. The runner
returns detached results including events, their indexed details, the
initial faults, reference records and the final memory snapshot.

## Follow one access

To enable paging on a normal simulation, configure the existing process
manager. Manual mapping and a disabled TLB remain the API defaults to
preserve the original [memory demonstration](MEMORY_MANAGEMENT.md).

```cpp
using namespace kernelx;
MemoryConfig config;
config.physical_bytes = 3 * config.page_size;
config.tlb_capacity = 8;
config.replacement = ReplacementAlgorithm::Lru;
ProcessManager os{config};
auto pid = os.create({"worker", 10});
auto& vm = os.memory();
vm.reserve_page(pid, VirtualPage{2});
auto first = vm.read(pid, VirtualAddress{554});  // Loaded into PFN 0, PA 42
auto hit = vm.write(pid, VirtualAddress{555});   // TLB hit, PA 43, dirty
auto snapshot = vm.snapshot();
```

1. [AddressTranslator](engine/src/memory/AddressTranslator.cpp) validates
   PID and the precise byte limit before any TLB lookup. This also protects
   the unused tail of a partial last page on a warm cache.
2. A [TLB](engine/include/memory/Tlb.hpp) line is keyed by (PID, VPN).
   A hit supplies the frame and permissions. The translator skips the
   page-table search, checks rights and verifies reverse ownership before
   resolving the physical byte. A stable reference to the live page-table
   node lets it update accessed and dirty bits without a second copy.
3. A miss consults the same page table used in manual mode. A missing
   reservation yields Unmapped. Demand mode checks permissions even on
   nonresident reservations. A forbidden operation cannot claim a
   frame. A permitted nonresident page records a NotPresent fault.
4. The [fault handler](engine/src/memory/PageFaultHandler.cpp) takes the
   lowest free frame if possible. Under pressure it asks the policy for
   a victim. A dirty victim triggers one abstract write-back. The manager
   invalidates its translation, removes the mapping, retains the virtual
   reservation and rights, and reuses the exact frame for the new owner.
5. The original operation retries once through the translator, bypassing
   another TLB lookup. A successful miss inserts one line. The logical
   reference keeps the initial status, final address, resolution and
   optional eviction. Failed operations never populate the TLB or set
   accessed or dirty bits.

The final result carries `Loaded` for free-frame service or `Replaced`
for eviction. `FreeOnly` permits demand loads while capacity lasts, then
returns `Exhausted`. Global scope considers all resident pages. Local
scope permits victims owned by the requester only, so full memory with
only peer frames yields `NoEligibleVictim`. Both failures retain
NotPresent and have no PA. Explicit map and allocate calls use free
frames only. A specific PFN requests initial placement. The simulator
has no pinned or reserved physical frames.

## Two independent eviction decisions

| Mechanism | Choice | Effect |
| --- | --- | --- |
| TLB LRU | Least recent lookup hit or insertion, with PID then VPN for ties | Drop one cached translation. The resident page stays mapped. |
| Physical FIFO | Earliest residency load | Hits leave the load order unchanged. |
| Physical LRU | Oldest use, initialized on load | Every successful reference, including a TLB hit, refreshes recency. |
| Physical Optimal | No future use first, otherwise farthest next use | Requires the complete predefined trace. |

The [policy interface](engine/include/memory/PageReplacement.hpp) records
loads, references and removals using per-run sequence numbers. The frame
allocator supplies live candidates in ascending PFN order. Equal scores
keep the lowest PFN. A freed and reloaded page begins a new residency.

For Optimal, call `prepare_trace` before the first access and
`finish_trace` at the end. The engine indexes future uses by PID and VPN,
then searches for the first position strictly after the current one.
It checks sequence, PID, full address and operation before each access.
A mismatch, missing trace, overrun or unfinished replay raises an error.
The trace runner performs both calls. FIFO and LRU decide online.

Optimal gives a lower bound on **fault count** for equal-sized pages,
fixed capacity, global replacement, identical initial state and an
unchanging valid reference stream. If another policy discards a page
needed earlier, keeping it until that use can save a fault. Discarding
the page needed farthest away cannot force an earlier reload of that
page. Repeating this exchange produces the Optimal choices without
increasing faults. Real operating systems lack this future information.
The bound says nothing about minimizing dirty writes or elapsed time.

### Invalidation and cost

Protect, unmap, free and physical replacement invalidate the affected
line before changing the PTE. Exec and termination invalidate the owner's
whole cache footprint before teardown. Fork starts empty. A PID-tagged
cache needs no flush on context switch. `invalidate_tlb(pid, vpn)`,
`invalidate_tlb(pid)` and `flush_tlb()` count actual removals. Reset drops
the entire run, including history and counters. All stored lines are valid.
Invalid lines are removed. Snapshots own values and retain no references.

A write-back records the old owner, VPN, PFN, incoming page, policy and
dirty flag. Clean eviction, explicit release and teardown produce no
write-back. The simulation stores no bytes and performs no disk I/O.
Translation, fault service and write-back cost zero virtual ticks.
[Kernel event order](SIMULATION_MODEL.md) still exposes each step.

The ordered TLB uses O(log C) lookup and an O(C) scan on overflow for C
lines. FIFO and LRU scan F resident frames and look up their ages in an
ordered map, taking O(F log(F + 1)) time. Optimal also searches ordered
next-use lists, bounded by O(F log(R + 1)) additional time for R requests.
History and future-use indexes grow with trace length. CLI frame tables
replay actual PFNs and victim records, check the final ownership snapshot,
and can print O(R × F) entries.

## Read the counters

| Measurement | Convention |
| --- | --- |
| TLB lookups | Hits + misses. Each enabled, in-range PID/address attempt counts once, including unallocated and denied requests. Invalid PID or address and disabled caching bypass lookup. |
| Hit and miss ratios | Hits / lookups and misses / lookups. A cached permission denial is a translation-cache hit. |
| TLB evictions and invalidations | Capacity displacements and explicit or coherence removals have separate counts. |
| Page references | Initial Success + NotPresent. InvalidSpace, InvalidAddress, Unmapped and PermissionDenied are excluded. Manual mode reports absence before access permissions. |
| Page hits and faults | Initially resident successes and initially nonresident references. A resolved fault still counts once as a fault. |
| Page fault rate | Page faults / page references. All ratios return zero when their denominator is zero. |
| Loads and evictions | Loads include explicit maps and demand loads. Evictions count physical replacements only. Dirty evictions and write-backs increase together. |
| Capacity | Occupied frames come from the allocator. Free = total − occupied. Separate counters record failed FreeOnly loads and missing eligible victims. |

`references()` records every request, including rejected attempts.
`performance()` reports the table above. `statistics()` retains the
broader translation totals, including access violations. A recovered
fault belongs to both faults and successes. Attempts equal successes
+ faults − resolved. The original fault stays in `faults()`.

## Belady’s anomaly

The trace is `1 2 3 4 1 2 5 1 2 3 4 5`. The following results come from
`kernelx_paging --belady`, with a four-entry TLB. All accesses are reads.

| Policy | Frames | Faults | Hits | Fault rate | Evictions |
| --- | ---: | ---: | ---: | ---: | ---: |
| FIFO | 3 | 9 | 3 | 0.7500 | 6 |
| LRU | 3 | 10 | 2 | 0.8333 | 7 |
| Optimal | 3 | 7 | 5 | 0.5833 | 4 |
| FIFO | 4 | 10 | 2 | 0.8333 | 6 |
| LRU | 4 | 8 | 4 | 0.6667 | 4 |
| Optimal | 4 | 6 | 6 | 0.5000 | 2 |

FIFO leaves page 1 oldest after hits at steps 5 and 6 with four frames.
Loading page 5 at step 7 evicts page 1, needed immediately at step 8.
The rest of that four-frame run faults on every reference. With three
frames, pages 1 and 2 had already been reloaded and survive step 7.
The larger resident set need not contain the smaller one. That is why
adding a frame can increase FIFO faults.

The table below condenses the generated FIFO rows. Each list is in PFN
order, starting at zero. All entries belong to P1. The CLI also prints
TLB outcomes and physical byte addresses for all six runs.

| Step | VPN | Three frames before → after | Result | Evicted | Four frames before → after | Result | Evicted |
| ---: | ---: | --- | --- | ---: | --- | --- | ---: |
| 1 | 1 | [] → [1] | fault | - | [] → [1] | fault | - |
| 2 | 2 | [1] → [1,2] | fault | - | [1] → [1,2] | fault | - |
| 3 | 3 | [1,2] → [1,2,3] | fault | - | [1,2] → [1,2,3] | fault | - |
| 4 | 4 | [1,2,3] → [4,2,3] | fault | 1 | [1,2,3] → [1,2,3,4] | fault | - |
| 5 | 1 | [4,2,3] → [4,1,3] | fault | 2 | [1,2,3,4] → [1,2,3,4] | hit | - |
| 6 | 2 | [4,1,3] → [4,1,2] | fault | 3 | [1,2,3,4] → [1,2,3,4] | hit | - |
| 7 | 5 | [4,1,2] → [5,1,2] | fault | 4 | [1,2,3,4] → [5,2,3,4] | fault | 1 |
| 8 | 1 | [5,1,2] → [5,1,2] | hit | - | [5,2,3,4] → [5,1,3,4] | fault | 2 |
| 9 | 2 | [5,1,2] → [5,1,2] | hit | - | [5,1,3,4] → [5,1,2,4] | fault | 3 |
| 10 | 3 | [5,1,2] → [5,3,2] | fault | 1 | [5,1,2,4] → [5,1,2,3] | fault | 4 |
| 11 | 4 | [5,3,2] → [5,3,4] | fault | 2 | [5,1,2,3] → [4,1,2,3] | fault | 5 |
| 12 | 5 | [5,3,4] → [5,3,4] | hit | - | [4,1,2,3] → [4,5,2,3] | fault | 1 |
