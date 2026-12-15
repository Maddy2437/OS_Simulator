# Current browser limits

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
  main. Browser branching adds one job. The timeline lists the active
  branch's own checkpoints. Comparison selectors include other branches.
- Execution position is the number of completed events. The sequence column
  is the insertion ID. Tick seek covers recorded history only. Pause can
  finish an in-flight batch. The event list is paged, but histories and
  checkpoints remain resident. Full CPU and memory projections and dense
  timeline markers can become expensive on long traces.
- The build requires Emscripten. Generated binaries are excluded from Git.
  Chromium is the verified browser. Other engines, automated accessibility
  audits, remote hosting and production network performance remain unverified.
  See [frontend testing](FRONTEND_TESTING.md).
