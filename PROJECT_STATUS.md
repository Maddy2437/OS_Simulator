# KERNELX project status

**Day 6 of 10 · 14 December 2026 · Translation caching and page replacement**

| Item | Verified result |
| --- | --- |
| Repository | [Maddy2437/OS_Simulator](https://github.com/Maddy2437/OS_Simulator), public, branch `main` |
| Code and tests | [99a7620b7d370c29c4ae7f0adf839c7672d4f422](https://github.com/Maddy2437/OS_Simulator/commit/99a7620b7d370c29c4ae7f0adf839c7672d4f422) |
| Implementation and technical guides | [3ca2bda21b24d56a6633806e14b15aa4db7dabeb](https://github.com/Maddy2437/OS_Simulator/commit/3ca2bda21b24d56a6633806e14b15aa4db7dabeb) |
| Current tip including handoff | [Main history](https://github.com/Maddy2437/OS_Simulator/commits/main/) or `git rev-parse origin/main` after fetching |
| Native | Debug, Release, tests-off Release and a clean Release from the published source passed. |
| GoogleTest | 172 passed, zero failed in Debug, Release, clean Release and ASan/UBSan. The 29 paging tests extend the 143-test baseline. Leak checking was disabled. |
| Independent validation | 300 paging runs with 19,200 reference rows and 1,200 scheduling comparisons per Debug and Release build. The fresh export reproduced both checks. |
| Browser | Production build and Chromium checks at widths 1440, 1024, 390 and 320 passed. No frontend changes. |

## Current capabilities

The [paging subsystem](PAGING_PERFORMANCE.md) adds a configurable,
process-tagged LRU TLB and demand fault handling to the [memory manager](MEMORY_MANAGEMENT.md).
It records cache outcomes, page references, frame changes, dirty write-backs
and fault resolutions in the original [event kernel](SIMULATION_MODEL.md).
The CLI compares FIFO, LRU and offline Optimal on independent runs.

On the classic Belady trace, increasing capacity from three to four frames
raises FIFO faults from 9 to 10. LRU drops from 10 to 8 and Optimal from
7 to 6. The [step tables](PAGING_PERFORMANCE.md) show each victim.
The [process manager](PROCESS_MANAGEMENT.md) still controls image and
address-space lifetime. All six [CPU schedulers](CPU_SCHEDULING.md)
preserve their timelines, decisions and metrics under memory pressure.

```bash
cmake -S . -B build-Release -DCMAKE_BUILD_TYPE=Release
cmake --build build-Release --parallel 4
ctest --test-dir build-Release --output-on-failure
./build-Release/engine/kernelx_paging --demo
./build-Release/engine/kernelx_paging --belady
./build-Release/engine/kernelx_paging --file engine/examples/isolation.trace --frames 2 --tlb 4
python3 engine/tests/paging_oracle.py ./build-Release/engine/kernelx_paging
```

## Limits and next milestone

- The library defaults to manual mapping and a disabled TLB for existing
  clients. Enable demand service and cache capacity in MemoryConfig.
- Only reserved virtual pages can be demand-loaded. There is no pinning,
  shared memory, copy-on-write, byte storage, swap or disk latency.
  A dirty write-back is an event with zero virtual duration.
- Optimal requires a complete trace. Full event and access histories
  consume memory proportional to recorded activity.
- LeakSanitizer remains unverified. The dashboard is still a preview.
  WebAssembly, visualization, time travel, CI and deployment remain open.

Day 7 awaits its implementation brief. No Day 7 work has started.
Frontend visualization is deferred to Day 8. See the [test guide](TESTING.md),
[architecture](ARCHITECTURE.md) and [daily log](DAILY_LOG.md).
