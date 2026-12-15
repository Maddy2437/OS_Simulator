# Current browser limits

The [final validation](FINAL_VALIDATION_REPORT.md) covers Chromium and the [deployed build](DEPLOYMENT.md). See the
[issue register](RELEASE_READINESS.md), [QA cases](QA_REPORT.md) and
[measured limits](PERFORMANCE_BENCHMARKS.md). The demonstrated browser load
was 12 jobs and 8,436 events. The one-million-event result covers the native
event kernel. Browser performance, memory use and accessibility outside the
tested cases remain open. PID, type and tick filters support structured search.
There is no free-text history index.

The application has no runtime dependency on an external simulation service.
Installation still requires tool and package downloads unless cached. npm
flagged the esbuild postinstall script for review. The tested SDK setup action
declares an older runtime and ran on Node 24. Recheck it on runner upgrades.

- This build targets a single browser tab. Workloads, checkpoints and branches
  live in memory. Reset, reload and applying a scenario discard them.
  There is no import/export UI or persistent debugger archive.
- The editor supports 1–12 jobs, arrivals at ticks 0–1000, CPU bursts 1–100,
  priority −99 to 99, one optional I/O wait of 1–100 ticks per job,
  quantum 1–100, and switch cost 0–20. The browser does not expose native
  fork, exec, wait, termination or manual page-management commands.
- Memory uses 256-byte pages, 16-bit addresses, 1–64 frames and 1–32
  tagged TLB entries. Use up to 100 ordered requests at ticks 0–1000.
  Timed addresses must fit the virtual range. The probe accepts up to
  1,000,000 so an invalid-address outcome can be examined.
- Referenced pages are reserved read/write, without execute permission.
  Other pages are unmapped. Translation probes are isolated. To change
  future memory operations edit the workload. Optimal needs the full trace,
  so arbitrary probes are unavailable in that mode. The simulator models
  metadata and zero-tick write-backs without program bytes or disk storage.
- The dashboard fault count covers demand faults. Memory Explorer also
  reports the broader count including protection and address failures.
  Process exit releases mappings. Inspect a checkpoint before exit for
  resident pages. The Belady comparison always uses the classic trace.
- Browser checkpoints occur every 25 events. A manual save is refused
  once the store has 1,000 snapshots. A session allows 12 branches including
  main. Browser branching adds one job per fork. Applying a draft requires at most 12 jobs and starts a new session. Moving across an insertion resets unsaved draft edits. The timeline lists the active
  branch's own checkpoints. Comparison selectors include other branches.
- Execution position is the number of completed events. The sequence column
  is the insertion ID. Tick seek covers recorded history only. Pause can
  finish an in-flight batch. The event list is paged, but histories and
  checkpoints remain resident. Full CPU and memory projections and dense
  Gantt charts can become expensive on long traces. Event ticks now share two SVG paths.
- The build requires Emscripten. Generated binaries are excluded from main. The Pages branch contains a built site.
  Chromium is the verified browser. Other engines, automated accessibility
  audits and production network performance remain unverified.
  See [frontend testing](FRONTEND_TESTING.md).
