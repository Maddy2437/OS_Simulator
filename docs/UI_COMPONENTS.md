# UI component map

| Entry point | Data and interaction |
| --- | --- |
| [App](../frontend/src/App.tsx) | Hash navigation, persistent controls, scenario selector, loading and offline states, capability checks |
| [Guide](../frontend/src/components/Guide.tsx) | Keyboard-dismissible help and debugger exercise |
| [Overview](../frontend/src/pages/Overview.tsx) | Engine metrics, ready and blocked counts, CPU chart, frames, recent event links and native decisions |
| [Processes](../frontend/src/pages/Processes.tsx) | Select a PID, show the PCB, transitions and executed segments, link to its address space |
| [Scheduling](../frontend/src/pages/Scheduling.tsx) | Applied workload and editable draft, timed references, independent scheduler comparison and completed-job averages |
| [Gantt](../frontend/src/components/Gantt.tsx) | CPU, idle and switch segments scaled by elapsed ticks, keyboard details, zoom and scroll |
| [Memory](../frontend/src/pages/Memory.tsx) | Frames, TLB lines, removals, PTEs, isolated address queries, reference and victim tables |
| [Events](../frontend/src/pages/Events.tsx) | Filter recorded prefix, sort, paginate, inspect payloads and seek by position |
| [Debugger](../frontend/src/pages/Debugger.tsx) | Timeline markers, cursor, manual and automatic checkpoints, seek, branches and structured changes |
| [Common](../frontend/src/components/common.tsx) | Semantic tables, panels, state badges, PID labels, metrics, page controls and empty messages |

[Styles](../frontend/src/styles.css) use local Inter and IBM Plex Mono.
The sidebar becomes a dialog at 900 pixels. Tables and long timelines
scroll within their panels. Labels accompany process colors and event types.
Keyboard focus reveals the same interval details as hover. Colors repeat
after eight PIDs, so use the labels to identify processes.

State selection and actions live in [workspace.ts](../frontend/src/store/workspace.ts).
The scheduler editor keeps a draft while mounted. Apply before leaving the page.
The unit tests use real engine output. Browser navigation and worker loading
are exercised separately by [Playwright](FRONTEND_TESTING.md).
