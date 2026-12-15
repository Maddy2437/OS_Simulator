# Design decisions

| Choice | Rationale and cost |
| --- | --- |
| C++20 | Value types, checked arithmetic, type-safe variants and defaulted equality support a small testable core. Building needs a modern compiler. |
| WebAssembly in a worker | Compile the same core for a browser without a running server. This adds a toolchain, module loading and serialization costs. Native targets remain independently buildable. |
| Discrete events | Jump directly to the next timestamp. A long idle span costs one step, but intermediate states need explicit events when they matter. |
| Signed 64-bit ticks | Reject negative input before use and avoid floating-point drift. The time range is finite. Units are abstract ticks until a workload defines them. |
| Min-heap and stable sequence | The pair (time, sequence) gives deterministic FIFO ties across event types. Insertion and extraction cost O(log n), inspection O(1). No arbitrary cancellation is supported. |
| Variant payloads | The alternative identifies its own event type. A timer cannot accidentally carry a process ID. A new event type requires reviewing exhaustive visitors. |
| Engine-owned history | A contiguous vector gives cheap appends and indexed reads. Space grows linearly with processed events. Long runs will require a retention policy. |
| UI boundary | React owns presentation. Zustand stores detached simulation results, session status, applied inputs and UI preferences. The URL selects the page. No substitute scheduler, fake clock or mock counters run in JavaScript. |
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

## Day 3 decisions

| Decision | Rationale and trade-off |
| --- | --- |
| One manager owns one engine | Private kernel mutation keeps schedule, clock, callbacks, cancellation and reset together. The original standalone engine remains usable independently. |
| Strong PID and stable table ownership | A scoped ID distinguishes processes from ticks. Map-owned noncopyable PCBs remain addressable by PID after exit. Retaining them consumes memory until reset. |
| One heap with explicit cancellation | A vector with the standard heap algorithms exposes elements for O(n) deadline removal. This avoids cancelled work extending virtual time or appearing as executed. The ordering comparator and sequence rules are unchanged. |
| CPU endpoints instead of one event per tick | One pending endpoint represents the next planned I/O boundary or burst completion. Charge elapsed ticks at every delivered event. Replacing a deadline queues a same-tick notice first so a paused kernel stays resumable. |
| Typed commands and shared notifications | Dedicated payloads drive context completion, dispatch and slice boundaries. Lifecycle facts use a shared enum-tagged notification. Its optional related PID uses the reserved zero value internally. This reduced native event size from 40 to 32 bytes on the measured ABI. |
| Reservation through dispatch | During switching, the selected PID remains Ready, so the overhead contributes to waiting. Later arrivals do not steal that reservation. A killed target releases it. |
| FIFO selection seam | An optional callback can inspect the ready queue and process table. Only the default front-of-queue choice ships in this milestone. Selector errors occur inside kernel dispatch and mark the run Failed. |
| Simulated calls | Fork copies work position, exec preserves lifetime identity and wait targets one direct child. Historical rows allow inspection without implementing host resources or Unix reaping. |

## Day 4 decisions

| Decision | Rationale and trade-off |
| --- | --- |
| Same-tick scheduling point | Immediate selection on the first admission hid shorter simultaneous jobs. Queuing one decision behind existing triggers lets policies inspect all eligible jobs and keeps the original kernel order. |
| Single pending CPU deadline | The earlier of natural completion, blocking or RR expiry determines the event. Natural boundaries win ties. Preemption cancels the old endpoint. |
| Read-only policy ranking | Stable scanning keeps one authoritative ready queue. Ranked selection costs O(R log N) with R ready and N table entries. The benchmark exposes this cost. |
| Recheck preemptive reservations | A shorter or higher-priority job arriving during switching can win before dispatch without a zero-length execution or a second charge. |
| Trace-based analysis | CPU slices, switch notifications and PCB transitions retain the evidence behind each number. Full histories consume space proportional to delivered events and slices. |
| Fresh state for comparisons | Construct a new manager per run. The same input and options produce stable sequences, decisions and metrics independent of policy order. |
