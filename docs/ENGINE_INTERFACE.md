# Proposed browser contract · not implemented

React will call a typed service in `frontend/src/services/`. The service owns
WebAssembly loading and calls a narrow export in `bindings/wasm/`. Only this
adapter understands linear memory, native object handles or allocation. The engine
has no dependency on the DOM, JavaScript, JSON or the binding's memory layout.

Version 1 will serialize UTF-8 JSON. Ticks and sequence IDs use decimal strings
to preserve every 64-bit value in JavaScript. Process IDs are positive signed
32-bit integers. The request ID correlates responses and is separate from event IDs.

```json
{"v":1,"id":"a","op":"schedule","at":"2","payload":{"type":"ProcessArrival","pid":2}}
{"v":1,"id":"b","op":"step"}
```

For an isolated example where the first command schedules the only event, the
step result could be

```json
{"v":1,"id":"b","ok":true,"state":{"now":"2","pending":0,"historySize":1},"event":{"at":"2","sequence":"1","payload":{"type":"ProcessArrival","pid":2}}}
```

Other payloads use `{"type":"TimerInterrupt"}`, `{"type":"IoRequest","pid":2}`
or `{"type":"IoCompleted","pid":2}`. A successful schedule returns
the assigned sequence. Step processes at most one event. An empty step returns
`event: null` and unchanged state. Run returns a processed count and the new
history range. Reset clears the run, including the history cursor. A read-only
state request resynchronizes the UI after loading.

```json
{"v":1,"id":"c","ok":false,"error":{"code":"PAST_EVENT","message":"Cannot schedule before the current tick."}}
```

The Day 2 native API also exposes status, an attempts count and per-event
outcomes. The adapter should expose these with one-based execution order.
Bounded runs should yield to the UI between batches. A handler failure can change
state before the exception is raised. Return the Failed state and log delta in that
case and require reset. Only input rejection leaves the previous state untouched.

The adapter validates versions, payload tags, integers and bounds, and translates
native exceptions into stable errors such as INVALID_INPUT, PAST_EVENT and OVERFLOW.
Commands run serially per instance. Apply each successful state and event delta
together in the store. On a rejected command retain the last confirmed state.
On module load failure, expose a disconnected state and disable execution.
No request in this document is wired to the current UI.
