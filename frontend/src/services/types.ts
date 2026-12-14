export const algorithms = {
  fcfs: 'FCFS',
  sjf: 'SJF',
  srtf: 'SRTF',
  rr: 'Round Robin',
  priority: 'Priority',
  'priority-preemptive': 'Preemptive priority',
}
export type Algorithm = keyof typeof algorithms
export type Policy = 'FIFO' | 'LRU' | 'Optimal'
export type Access = 'Read' | 'Write' | 'Execute'
export type Job = {
  name: string
  arrival: number
  burst: number
  priority: number
  ioAfter: number
  ioDuration: number
}
export type Probe = { pid: number; address: number; access: Access }
export type Scenario = {
  name: string
  algorithm: Algorithm
  quantum: number
  overhead: number
  jobs: Job[]
  policy: Policy
  frames: number
  tlb: number
  accesses: (Probe & { at: number })[]
}
export type Capabilities = {
  version: number
  algorithms: Algorithm[]
  policies: Policy[]
  processes: boolean
  scheduling: boolean
  memory: boolean
  events: boolean
  debugger: boolean
  branches: boolean
  comparison: boolean
}
export type Lifecycle = 'New' | 'Ready' | 'Running' | 'Blocked' | 'Terminated'
export type Transition = { pid: number; at: number; from: Lifecycle; to: Lifecycle; cause: string }
export type Process = Omit<Job, 'ioAfter' | 'ioDuration'> & {
  pid: number
  state: Lifecycle
  pc: number
  parent: number | null
  remaining: number
  cpu: number
  ioDue: number | null
  blocked: number
  waiting: number
  completion: number | null
  turnaround: number | null
  response: number | null
  transitions: Transition[]
}
export type Metrics = {
  elapsed: number
  cpu: number
  idle: number
  switching: number
  switches: number
  completed: number
  waiting: number
  response: number
  turnaround: number
  utilization: number
  throughput: number
}
export type Slice = { start: number; end: number }
export type Segment = Slice & {
  pid: number | null
  from: number | null
  reserved: number | null
  kind: 'CPU' | 'Idle' | 'Switch'
}
type Owner = { pid: number; vpn: number }
type Page = {
  vpn: number
  frame: number | null
  permissions: string
  present: boolean
  accessed: boolean
  dirty: boolean
}
type Line = Owner & { frame: number; permissions: string; valid: boolean; lastUse: number }
type Replacement = { victim: Owner; incoming: Owner; frame: number; dirty: boolean; policy: Policy }
type Translation = Probe & {
  vpn: number
  offset: number
  at: number
  frame: number | null
  physical: number | null
  status: 'Success' | 'InvalidSpace' | 'InvalidAddress' | 'Unmapped' | 'NotPresent' | 'PermissionDenied'
  resolution: 'None' | 'Loaded' | 'Replaced' | 'Exhausted' | 'No eligible victim'
}
export type Reference = Translation & {
  initial: Translation['status']
  tlb: 'Hit' | 'Miss' | 'Bypass'
  replacement: Replacement | null
}
export type Memory = {
  policy: Policy
  pageSize: number
  total: number
  occupied: number
  free: number
  utilization: number
  faults: number
  allFaults: number
  evictions: number
  writes: number
  faultRate: number
  capacity: number
  hits: number
  misses: number
  hitRatio: number
  invalidations: number
  tlbEvictions: number
  tlb: Line[]
  references: Reference[]
  frames: (Owner & Page)[]
  spaces: { pid: number; limit: number; mapped: number; pages: Page[] }[]
}
export type EventRow = {
  position: number
  sequence: number
  time: number
  type: string
  pid: number | null
  origin: number
  outcome: string
  related: number | null
  space: string | null
  data:
    | Translation
    | Page
    | Line
    | Replacement
    | { bytes: number }
    | { address: number; access: Access; reference?: number }
    | null
  transitions: Transition[]
  decisions: { pid: number; other: number | null; reason: string }[]
  slices: (Slice & { pid: number })[]
}
export type Checkpoint = {
  id: number
  branch: number
  position: number
  time: number
  kind: 'Initial' | 'Automatic' | 'Manual' | 'Branch'
}
export type State = {
  time: number
  status: 'Ready' | 'Completed' | 'Paused' | 'Failed' | 'Created'
  pending: number
  position: number
  branch: number
  running: number | null
  target: number | null
  ready: number[]
  metrics: Metrics
  memory: Memory
  processes: Process[]
  segments: Segment[]
  events: EventRow[]
  branches: { id: number; name: string; fork: number; parent: number | null }[]
  checkpoints: Checkpoint[]
}
type Difference = number | number[] | Owner | Page | Line | Pick<Process, 'state' | 'pc' | 'remaining'> | null
export type Diff = { identical: boolean; rows: { label: string; before: Difference; after: Difference }[] }
export type ScheduleResult = Metrics & { algorithm: Algorithm }
export type PagingResult = { policy: Policy; frames: number; faults: number; references: Reference[] }

export type Mutation =
  | { op: 'load'; scenario: Scenario; preview: number }
  | { op: 'advance'; steps: number }
  | { op: 'back' | 'state' | 'checkpoint' }
  | { op: 'seek'; position: number }
  | { op: 'time'; time: number }
  | { op: 'restore' | 'select'; id: number }
  | { op: 'fork'; name: string; burst: number }
export type Command =
  | Mutation
  | { op: 'capabilities' | 'compare' | 'belady' }
  | ({ op: 'probe' } & Probe)
  | { op: 'diff'; a: number; b: number }
export type Result =
  (State & { offset: number }) | Capabilities | ScheduleResult[] | PagingResult[] | Reference | Diff
export type Reply =
  { ok: true; value: Result } | { ok: false; code: 'INVALID_INPUT' | 'ENGINE' | 'LOAD'; message: string }
export type Request = { id: number; url: string; command: Command }
export type Response = { id: number; reply: Reply }
export type Session = { request(op: string, args: Command): Reply; delete(): void }
export type Factory = (options?: { wasmBinary: Uint8Array }) => Promise<{ Session: new () => Session }>
