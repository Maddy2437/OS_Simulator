# Simulation model

The logical clock is a signed 64-bit tick count. Events at the same tick have a unique unsigned insertion sequence. The kernel rejects past events and orders pending work by (tick, sequence). Inserting at the current tick appends after its already queued peers. Cancellation can leave gaps. The event number in the transport counts completed dispatches. It can advance several times while the tick stays unchanged.

## Arrival and scheduling

```mermaid
flowchart TD
  A["Arrival event for a new PCB"] --> R["Admit at the ready tail"]
  R --> S["Request a same-tick scheduling point"]
  S --> O{"CPU owner or reservation?"}
  O -->|Idle| C["Select from the ready queue"]
  O -->|Running| P["Evaluate interruption rules"]
  O -->|Switching| W["Wait for switch completion"]
  C --> H{"Immediate PID change?"}
  H -->|Yes| W
  H -->|No| D["Dispatch and book one deadline"]
  W --> V["Confirm reservation or redirect"]
  V --> D
```

Preloaded arrivals follow input order at equal times. A pending decision absorbs further triggers before it executes. A switch reservation remains ready. First dispatch, dispatch after idle and same-owner continuation are free. An immediate change of owner counts once even with zero overhead. At switch completion, SRTF and preemptive priority can redirect to a strictly better ready job.

## CPU preemption

```mermaid
flowchart TD
  A["Charge elapsed CPU work once"] --> B{"Burst finished or I/O due?"}
  B -->|Yes| C["Exit or block"]
  B -->|No| D{"RR expiry pending?"}
  D -->|Yes| E["Requeue behind same-tick admissions"]
  D -->|No| F{"Strictly better preemptive candidate?"}
  F -->|Yes| G["Cancel stale CPU deadline and requeue owner"]
  F -->|No| H["Continue current slice"]
  E --> J["Choose next ready job"]
  G --> J
  C --> J
```

RR expiration is handled at the decision point so simultaneous admissions enter before the old owner. Completion wins over a coincident expiry. Equal rank preserves the current owner. Closed intervals use [start, end), so two adjacent owners never receive credit for the same tick.

## Planned I/O

```mermaid
flowchart TD
  Run["Running job reaches its I/O boundary"] --> B["Close CPU slice and mark Blocked"]
  B --> W["Schedule IoCompleted at current tick plus duration"]
  B --> N["Offer CPU to another ready job or idle"]
  W --> Q["Wake and append to Ready"]
  Q --> S["Reconsider scheduling"]
  S --> D{"Selected?"}
  D -->|Yes| R["Resume remaining burst"]
  D -->|No| T["Accumulate ready wait"]
```

Browser jobs allow one planned wait. The engine also has native child waits. A timed memory request executes independently of the CPU owner. Demand faults, translation retries and dirty write-backs are synchronous model operations with queued notices. They impose no I/O delay. Inspecting a notice can therefore show an already updated mapping.

## Inspection boundaries

A step completes one handler and its synchronous work. A handler may enqueue new same-tick events. A snapshot excludes partially executed handlers and includes pending events. Tick seek chooses the last recorded boundary at or before the tick. Event zero restores setup even when tick zero contains transitions. Pause stops additional browser batches after any in-flight command. Restore installs another consistent state. Ordinary forward dispatch cannot move the clock backward.

[Detailed kernel rules](../SIMULATION_MODEL.md) · [CPU policies](../CPU_SCHEDULING.md) · [Replay model](../REPLAY_MODEL.md)
