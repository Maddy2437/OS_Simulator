import { Bug, Cpu, Layers3, LayoutDashboard, MemoryStick, SquareTerminal } from 'lucide-react'

export const modules = [
  {
    id: 'processes', label: 'Process Explorer', icon: Layers3,
    summary: 'Inspect process states and control blocks.',
    detail: 'Select a process to inspect its ID, parent, state and transition history. Process creation and blocking require the process manager.',
  },
  {
    id: 'scheduling', label: 'CPU Scheduling', icon: Cpu,
    summary: 'Compare algorithms and CPU timelines.',
    detail: 'Compare how FCFS, SJF, SRTF, Round Robin and both priority policies schedule the same workload. Timelines require the scheduler.',
  },
  {
    id: 'memory', label: 'Memory Explorer', icon: MemoryStick,
    summary: 'Explore page tables and address translation.',
    detail: 'Follow a virtual address through the TLB and page table to a physical frame. Translation requires the memory manager.',
  },
  {
    id: 'debugger', label: 'Execution Debugger', icon: Bug,
    summary: 'Step through events and revisit past states.',
    detail: 'Step forward, restore earlier snapshots and compare simulation states. The native engine can step forward today. Browser controls and time travel are planned.',
  },
]
export const pages = [
  { id: 'overview', label: 'Overview', icon: LayoutDashboard },
  ...modules,
  { id: 'events', label: 'Event Log', icon: SquareTerminal },
]
export const repository = 'https://github.com/Maddy2437/OS_Simulator'
