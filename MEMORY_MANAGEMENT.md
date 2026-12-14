# Virtual memory and paging

The native engine models byte addresses, page residency, ownership,
permissions and access metadata. It does **not** store program bytes.
A read resolves an address, a write also marks the page dirty, and an
execute request checks instruction-fetch permission. None runs host code.

For demand paging, TLB caching, dirty evictions and the Belady comparison,
see the [paging guide](PAGING_PERFORMANCE.md).

## Run the six manual mapping scenarios

```bash
cmake -S . -B build-Release -DCMAKE_BUILD_TYPE=Release
cmake --build build-Release --parallel 4
./build-Release/engine/kernelx_memory_demo
./build-Release/engine/kernelx_tests --gtest_filter='Memory*.*'
```

The [demo](engine/src/memory_demo.cpp) uses one FCFS run. P1 and P2 have
separate page tables. The simulator pauses at tick 2 for inspection,
then resumes after P1 is terminated.

| Scenario | Observed result |
| --- | --- |
| A · Translation | P1 VA 554 → VPN 2, offset 42 → PFN 5 → PA 1322 |
| B · Isolation | P2 VA 554 → VPN 2, offset 42 → PFN 0 → PA 42 |
| C · Missing mapping | P1 VA 1834 → VPN 7, offset 42 → Unmapped, no physical address |
| D · Protection | A write to P1's read-only VPN 2 returns PermissionDenied and no physical address. The dirty bit stays clear. |
| E · Exhaustion | Filling from VPN 8 uses the last 62 frames. Allocating VPN 70 returns Exhausted with 64 allocated, 0 free and utilization 100%. |
| F · Cleanup | Terminating P1 releases 63 frames. P2 still resolves VA 554 to PA 42 and receives PFN 1 on its next allocation. |

At tick 10 P2 exits. All 64 frames are free. The five accesses produced
three successes and two faults, including one permission violation.
The exhaustion count is separate from translation faults.

## Configuration

[MemoryConfig](engine/include/memory/MemoryTypes.hpp) is validated before
physical memory construction and before accepting a process limit.

| Parameter | Default | Rule |
| --- | ---: | --- |
| virtual_bits | 16 | 1–64 bits |
| physical_bits | 16 | 1–64 bits |
| page_size | 256 bytes | Positive power of two |
| physical_bytes | 16,384 | Positive, page aligned, fits physical width |
| max_virtual_bytes | 65,536 | Positive, page aligned, fits virtual width |
| tlb_capacity | 0 | Zero bypasses translation caching. A positive capacity enables LRU caching across PIDs. |
| replacement | Manual | Manual, FreeOnly, Fifo, Lru or Optimal |
| scope | Global | Global allows any resident victim. Local limits eviction to the requester. |
| ProcessConfig.memory_bytes | 0 | Zero selects the configured maximum. A positive value gives an exact per-image limit up to that maximum. |

The defaults give 64 physical frames and up to 256 VPNs per process.
Changing a width does not implicitly resize either byte limit. The final
virtual page of an image can be partial. For example, a 257-byte image
admits bytes 0–256. Mapping its second page cannot make byte 257 legal.

The byte count must fit an unsigned 64-bit integer. A width of 64 is valid,
but a size of exactly 2^64 bytes cannot be represented. Validation checks
the bit width of the last byte. The page count is 1 + (limit − 1) / page_size
with integer division. Both formulas avoid intermediate overflow.

## Mapping and frame ownership

[PhysicalMemory](engine/include/memory/PhysicalMemory.hpp) uses one
FrameAllocator and a sparse ordered map from each occupied PFN to its
unique (PID, VPN) owner. Automatic allocation picks the lowest available
PFN. A caller can also request a specific free PFN. Releasing a frame
checks the owner and moves the lowest-free cursor back when appropriate.
No storage is allocated for simulated bytes or all possible frame numbers.
Scanning a contiguous occupied run after reuse can take linear time.
Owner lookup, insertion and removal use logarithmic map operations.

Each [VirtualAddressSpace](engine/include/memory/PageTable.hpp) holds a
sparse, single-level PageTable. One VPN lookup shows the exact mapping
without an additional page walk. This keeps the educational model small
even for large virtual limits. The table uses O(P) storage and O(log P)
lookup for P allocated virtual pages.

| Page state | Entry | Frame | Access outcome |
| --- | --- | --- | --- |
| Unallocated | Absent | None | Unmapped |
| Reserved | Present as a table row | None | NotPresent in manual mode. Demand mode checks rights before loading. |
| Resident | Present as a table row | Owned PFN | Permission check, then translation |

The PTE's optional PFN encodes its present bit. Frame zero is valid.
Read, write and execute permissions are independent. Defaults are read
and write enabled, execute disabled. A reference bit records any successful
access and dirty records a successful write since mapping. Permission
updates preserve both bits. Unmapping clears both and retains permissions.

| Operation on `os.memory()` | Effect |
| --- | --- |
| `reserve_page(pid, vpn, permissions)` | Allocate just the virtual page. |
| `map_page(pid, vpn, optional_frame)` | Back an existing reservation with a frame. |
| `allocate_page(pid, vpn, permissions, optional_frame)` | Reserve and map a fresh page in one call. |
| `unmap_page(pid, vpn)` | Release the physical frame and keep the reservation. |
| `free_page(pid, vpn)` | Unmap if needed and erase the virtual page. |
| `protect(pid, vpn, permissions)` | Update the rights of an allocated page. |

Explicit duplicate mappings, occupied frame requests and invalid releases
throw. Invalid VPNs, PFNs and absent entries report range errors. Automatic
allocation with no free frame returns AllocationStatus::Exhausted. It
preserves existing mappings and any prior reservation. A failed combined
allocation leaves no new virtual page.

## Translation and faults

[AddressTranslator](engine/src/memory/AddressTranslator.cpp) splits a
virtual address for diagnostics, checks the address space and exact byte
limit before indexing, and checks permissions and reverse frame ownership
on both TLB and page-table paths. For page size S the calculations are

- VPN = floor(VA / S)
- Offset = VA mod S
- PA = PFN × S + offset

For VA 554 and S = 256, the split gives 2 × 256 + 42. Mapping VPN 2
to PFN 5 gives 5 × 256 + 42 = **1322**. A checked frame number below
physical_bytes / S and an offset below S guarantee a representable PA.

The result includes PID, original address, VPN, offset, access type,
kernel tick, status and optional PFN and PA. Only Success has a PA.
PermissionDenied retains the PFN if resident. Failed accesses
do not set reference or dirty bits. An inconsistent reverse owner is
an internal invariant error rather than a simulated user fault.

| Fault status | Cause | Possible caller response |
| --- | --- | --- |
| InvalidSpace | Unknown or terminated PID | Check lifecycle and PID |
| InvalidAddress | Byte outside the process limit | Correct the address |
| Unmapped | Legal VPN with no reservation | Allocate a page if intended |
| NotPresent | Reservation without a resident frame | Map and retry in manual mode or inspect the demand resolution |
| PermissionDenied | Page forbids the requested operation | Review access intent and permissions |

Fault handling records one PageFault with PID, VA, VPN, access type,
reason and tick. Demand modes handle permitted NotPresent faults through
the same map path and retry once on success. The reference retains the
original fault and the final translation. In default Manual mode, the
caller controls mapping and retry.

```cpp
#include "process/ProcessManager.hpp"

using namespace kernelx;
ProcessManager os{Scheduler{SchedulingAlgorithm::Srtf}, 0, MemoryConfig{}};
auto pid = os.create({"editor", 8, 0, 1024});
auto& vm = os.memory();
vm.reserve_page(pid, VirtualPage{2}, {true, false, false});
os.pause_at(2);
os.run();
auto first = vm.read(pid, VirtualAddress{554});
if (first.status == TranslationStatus::NotPresent) {
    auto allocation = vm.map_page(pid, first.vpn, FrameId{5});
    if (allocation.status == AllocationStatus::Mapped) {
        auto retry = vm.read(pid, first.address); // PA 1322
        (void)retry;
    }
}
auto during = vm.snapshot();
os.resume(); // Natural exit releases the frame.
```

## Lifetime and inspection

The manager creates an empty space when it creates the PCB, including
future arrivals. Explicit PID-based memory commands can inspect or set up
a live process even while it is New, Ready or Blocked. They are simulator
commands, independent of host execution. Fork gives the child the same byte
limit and an empty private table. Exec validates the replacement, releases
the former image and creates a fresh space. Natural exit, explicit exit,
kill and pre-admission rejection all release pages in ascending VPN order.
Reset clears spaces, ownership, counters, events and details together.

`snapshot()` returns detached values for configuration, physical capacity,
owners, utilization, statistics, performance, cached translations and
spaces ordered by PID. Each space
includes its byte limit, page count, resident and unmapped counts, entries
and frame IDs in VPN order. Unmapped count is total minus resident, so it
includes reservations without a frame. Utilization is 100 × allocated / total.

Read, write and execute counts include rejected attempts. Their sum equals
successes plus faults minus resolved demand faults. The five fault-reason
counters partition the faults.
A permission violation is counted once even though two notices describe it.
Totals and `faults()` survive process exit until reset. Take a snapshot before
exit to preserve that process's table. Copy event details before another
memory command if retaining them. See [event ordering](SIMULATION_MODEL.md)
and [tests](TESTING.md) for trace and replay semantics.

The [paging counters](PAGING_PERFORMANCE.md) separate page misses from
translation-cache misses. A miss in a warm resident set can succeed
immediately via the page table. Check `references()` to inspect both
outcomes for each operation.
