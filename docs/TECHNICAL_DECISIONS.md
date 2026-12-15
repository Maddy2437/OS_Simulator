# Engineering trade-offs

These alternatives explain the implementation's constraints. Complexity describes individual operations and excludes projecting history unless stated.

| Problem | Chosen implementation and invariant | Alternative and cost |
|---|---|---|
| Repeatable time | A vector heap ordered by tick then insertion ID handles large idle gaps without iterating ticks. Push and pop take O(log E) comparisons for E pending events. | A tick loop does work during idle spans. The simple heap makes cancellation O(E) for search and rebuilding. |
| Process consistency | A single ordered PID table owns PCBs. Ready contains unique IDs. Blocked state belongs to PCBs and wakeups. Only one owner can receive CPU credit. | Policy-owned queues could diverge on exit or I/O. Deque duplicate checks and removal cost O(R) for R ready jobs. |
| Policy comparison | The common rank contract leaves accounting in ProcessManager. Equal keys keep insertion order. FIFO selection is O(1). Ranked scans take O(R log P) including ordered lookups among P PCBs. | Priority heaps would need updates for mutable burst state and stable ties. Scans also expose the actual losing rank. |
| Address isolation | Sparse single-level maps and owner checks preserve the page offset and isolate identical VPNs. A missing reservation, a nonresident page and denied access have different outcomes. | Dense byte arrays scale with configured capacity. This educational model omits actual memory contents and multilevel page walks. |
| Translation locality | An ordered map tagged by PID and VPN avoids flushing on every context switch. Cache lookup costs O(log T) for T lines. Unmap and permission edits invalidate lines. | A VPN-only key would require switching rules to prevent stale hits. Full-cache LRU eviction scans O(T) lines. |
| Physical pressure | Ordered frame traversal with ordered residency metadata costs O(F log F) for FIFO and LRU over F frames. A dirty victim emits one abstract write-back. | Extra policy queues could reduce selection work but add synchronization obligations. Optimal indexes all N future references and uses binary searches, up to O(F log N) additional selection work. Its future knowledge makes it an offline benchmark. |
| Historical navigation | Complete state plus immutable log blocks and deterministic replay allow inspection at individual events. Branches preserve futures. | Reversing each handler requires undo logic for every subsystem. Frequent checkpoints reduce replay distance but increase storage of pending inputs and live state. |
| Browser responsiveness | A single worker owns the WASM session. Versioned replies carry plain values and event deltas. Revisions guard asynchronous state changes. | A second JS simulator could give different results. Main-thread WASM competes with painting. Full tables and CPU slices still incur cloning costs. |

The [performance measurements](PERFORMANCE_BENCHMARKS.md) quantify these costs under defined workloads. The [limits](KNOWN_LIMITATIONS.md) bound what can be inferred from them.
