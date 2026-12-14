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

## Day 2 decisions

| Decision | Alternatives and consequences |
| --- | --- |
| One typed callback per variant alternative | A string-keyed map would require runtime tag checking. The variant index selects an array slot in constant time. Duplicate registrations are rejected. Multiple subscribers would need an explicit ordering policy. |
| Retain a callback during invocation | A local shared handle protects self-removal and keeps mutable callback state between calls. Copying a function on each invocation could duplicate its captured state. The trade-off is a reference count operation per handled event. |
| Single synchronous execution loop | Step, resume and bounded runs share the same dispatch path. No worker threads or locks enter the native kernel. Callers needing external pause points must use step or finite batches. |
| Derived public state | Copy small counters on inspection. A second mutable set of counters could drift from the queue or history. Full snapshot restoration remains separate. |
| Parallel outcome storage | Keep the original event vector for callers and add one outcome per event. A record is assembled on read. An allocation failure rolls back a partial append. This avoids storing event payloads twice. |
| Stop on handler exceptions | Rethrow the original exception and retain evidence until reset. Retrying automatically could repeat external side effects. Missing handlers are recorded as Unhandled so Day 1 workloads remain valid. |
| Preserve registrations across reset | A caller can reuse its configuration. Stateful handlers must be reset by the caller when a fresh workload needs identical initial conditions. |
| Separate benchmark executable | A steady clock belongs in the measurement harness. Isolating queue operations from preloaded engine execution makes each reported interval interpretable. |
