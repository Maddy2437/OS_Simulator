# Design decisions

| Choice | Rationale and cost |
| --- | --- |
| C++20 | Value types, checked arithmetic, type-safe variants and defaulted equality support a small testable core. Building needs a modern compiler. |
| WebAssembly later | Compile the same core for a browser without a running server. This adds a toolchain, module loading and serialization costs. Native targets remain independently buildable. |
| Discrete events | Jump directly to the next timestamp. A long idle span costs one step, but intermediate states need explicit events when they matter. |
| Signed 64-bit ticks | Reject negative input before use and avoid floating-point drift. The time range is finite. Units are abstract ticks until a workload defines them. |
| Min-heap and stable sequence | The pair (time, sequence) gives deterministic FIFO ties across event types. Insertion and extraction cost O(log n), inspection O(1). No arbitrary cancellation is supported. |
| Variant payloads | The alternative identifies its own event type. A timer cannot accidentally carry a process ID. A new event type requires reviewing exhaustive visitors. |
| Engine-owned history | A contiguous vector gives cheap appends and indexed reads. Space grows linearly with processed events. Long runs will require a retention policy. |
| UI boundary | React owns presentation. Zustand stores only sidebar and guide preferences. The URL selects the page. No substitute scheduler, fake clock or mock counters run in JavaScript. |
| CMake and GoogleTest | Prefer an installed GoogleTest config. Otherwise fetch an archive with a pinned SHA-256. Disabling tests removes that dependency for the demo. |
