# Using KERNELX

[Build and open the app](WASM_INTEGRATION.md). The first view pauses the
mixed workload at tick 24 after 267 events. P2 is running, three jobs are
ready and one is blocked. The CPU has executed 18 of 24 ticks. Select Reset
to see the same inputs before the first event.

## Reading the current branch

The scheduling editor includes jobs present at the current cursor. Seeking across a job insertion refreshes the draft. Applying it starts a fresh simulation with those inputs. If a new arrival changes the destination during a context switch, the Gantt detail names the eventual owner and the earlier reservation. Compare executed and pending events to distinguish checkpoints at the same tick.

## Controls and scenarios

Play advances the simulator in batches. Pause stops after the current batch.
Step forward and backward move by a single event. Several events can happen
at one tick. The double arrow runs to completion. Changing speed changes
playback pacing only. The header reports time and event position. On wider
screens it also links to the current branch and checkpoint.

The selector next to the page title replaces the session. Reset, changing
scenario, applying an edited workload or reloading the page clears the old
timeline, branches and checkpoints. Page navigation preserves the session.

| Scenario | What to try |
| --- | --- |
| Mixed workload | Inspect P5's I/O wait and P2's cached translation at the opening pause. |
| Process lifecycle | Follow P1 from dispatch to I/O and back into the ready queue. |
| Scheduling comparison | Compare all six policies. Change the switch cost and repeat. |
| Round Robin | Set quantum to 1, then 4. Compare the resulting timeline and switch count. |
| Page faults | Follow the repeated read, protected execute attempt and dirty eviction. |
| Page replacement | Change the frame count or policy, or compare all six Belady runs in Memory Explorer. |
| Time travel | Rewind a dirty eviction and branch from the original timeline. |

## Create a workload

Open **CPU Scheduling** or use the sliders button. Add or remove processes,
set names, arrival ticks, total CPU work and priority. Smaller priority values
win. Each job can block once after a positive number of CPU ticks strictly
inside its burst. Set I/O after to zero to disable blocking.

Choose a policy, switch cost and, for Round Robin, the quantum. Configure
frames, TLB capacity and page replacement. Expand **Timed memory references**
to add requests in nondecreasing tick order. Set the PID, byte address and
access type. Requests reserve read/write pages during setup. A request can
occur while a job is off the CPU. After exit, the same PID has no address
space. Removing a job removes its requests and renumbers the remaining PIDs.

Select **Apply workload**, then Play. The current chart and metrics always
refer to applied inputs. The comparison button independently schedules the
applied jobs with their I/O plans to completion. Memory commands are excluded
from that scheduling-only experiment.

## Read the views

- **Dashboard** shows CPU time, memory use, states and demand faults.
  Select a process name or an occupied frame to open its inspector.
- **Process Explorer** lists remaining work and state transitions. Select
  a name for program counter, CPU intervals, I/O and page ownership.
- **CPU Scheduling** draws half-open intervals. Hover or focus a bar for
  its start and end. Stripes mark switch overhead. Use plus and minus to
  zoom and scroll horizontally. Waiting counts time ready, turnaround
  ends at completion and response ends at first dispatch. Averages use
  completed jobs. See the [metric definitions](../SCHEDULING_METRICS.md).
- **Memory Explorer** lists allocated frames and sparse page-table entries.
  On the opening workload select P2 and read byte 552. VPN 2, offset 40
  and frame 5 yield byte 1320. Try Execute for a permission failure.
  A probe uses a copy so repeated probes cannot warm the live TLB.
  Use timed references for persistent effects. After exit, step backward
  to inspect the released pages.
- **Event Inspector** supports PID, event kind, inclusive time filters,
  execution order and sequence sorting. Select a row for its full payload.
  **Open in debugger** uses its execution position.

## Reproduce the debugger experiment

1. Select **Time travel** and use the double arrow. The original branch
   finishes at tick 17 after 117 events.
2. In **Debugger**, seek event 42 or tick 3. Create a checkpoint. The
   machine has two occupied frames and two demand faults.
3. Step forward once. At position 43 the fault count rises to three and
   the dirty write-back count rises to one. Make a second checkpoint and
   compare the two saved states.
4. Step backward. The original mapping and zero write-backs return.
   Restore the earlier checkpoint, run to completion and check the original
   four faults, two hits, four misses and tick 17.
5. Restore position 42 again. Fork with a three-tick job, then finish the
   branch. It ends at position 134, tick 23. Select main to return to the
   original tip. Branch changes preserve recorded history until reset.

Timestamp seek includes all recorded events through that time. Use event
position to stop inside a group sharing one tick. Seeking never extends
the recorded future. Use Play or Step forward to execute new events.
