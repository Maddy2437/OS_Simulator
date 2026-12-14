import { Bug, Cpu, Layers3, LayoutDashboard, MemoryStick, ListTree } from 'lucide-react'
export const pages = [
  { id: 'overview', label: 'Dashboard', title: 'System overview', icon: LayoutDashboard },
  { id: 'processes', label: 'Process Explorer', title: 'Process explorer', icon: Layers3 },
  { id: 'scheduling', label: 'CPU Scheduling', title: 'CPU scheduling', icon: Cpu },
  { id: 'memory', label: 'Memory Explorer', title: 'Memory explorer', icon: MemoryStick },
  { id: 'events', label: 'Event Inspector', title: 'Event inspector', icon: ListTree },
  { id: 'debugger', label: 'Debugger', title: 'Time-travel debugger', icon: Bug },
] as const
export type Page = (typeof pages)[number]['id']
export const repository = 'https://github.com/Maddy2437/OS_Simulator'
