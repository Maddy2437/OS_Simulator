import type { Access, Job, Scenario } from '../services/types'

export function job(
  name: string,
  arrival: number,
  burst: number,
  priority = 1,
  ioAfter = 0,
  ioDuration = 0,
): Job {
  return { name, arrival, burst, priority, ioAfter, ioDuration }
}
const access = (at: number, pid: number, address: number, access: Access = 'Read') => ({
  at,
  pid,
  address,
  access,
})
const defaults: Omit<Scenario, 'name' | 'jobs'> = {
  algorithm: 'rr',
  quantum: 2,
  overhead: 1,
  policy: 'FIFO',
  frames: 8,
  tlb: 4,
  accesses: [],
}

// Inputs only. The opening view pauses after the engine processes the first 24 ticks.
export const scenarios: Scenario[] = [
  {
    ...defaults,
    name: 'Mixed workload',
    quantum: 3,
    frames: 32,
    tlb: 8,
    policy: 'LRU',
    jobs: [
      job('compiler', 0, 12, 3),
      job('renderer', 1, 9, 1, 5, 9),
      job('database', 2, 11, 2),
      job('logger', 4, 8, 4),
      job('network', 6, 7, 2, 2, 9),
    ],
    accesses: [
      access(1, 1, 42, 'Write'),
      access(1, 1, 256),
      access(2, 1, 42),
      access(3, 1, 558),
      access(4, 2, 42),
      access(4, 2, 343),
      access(5, 2, 43),
      access(5, 2, 533, 'Write'),
      access(6, 2, 972),
      access(8, 3, 12),
      access(8, 3, 286),
      access(9, 3, 19),
      access(9, 3, 525),
      access(10, 3, 942, 'Write'),
      access(12, 4, 123),
      access(12, 4, 284),
      access(13, 4, 564),
      access(14, 4, 125),
      access(16, 5, 42),
      access(17, 5, 318),
      access(17, 5, 42),
      access(18, 5, 624, 'Write'),
      access(19, 1, 42),
      access(20, 1, 260),
      access(21, 1, 44),
      access(24, 2, 552),
      access(25, 3, 286),
      access(32, 4, 567),
      access(39, 3, 22),
      access(44, 5, 565),
    ],
  },
  {
    ...defaults,
    name: 'Process lifecycle',
    algorithm: 'fcfs',
    jobs: [job('reader', 0, 6, 1, 2, 3), job('worker', 1, 4, 3), job('writer', 3, 5, 2)],
  },
  {
    ...defaults,
    name: 'Scheduling comparison',
    algorithm: 'sjf',
    overhead: 0,
    jobs: [job('alpha', 0, 5, 3), job('beta', 1, 3, 1), job('gamma', 2, 8, 2), job('delta', 3, 2, 4)],
  },
  {
    ...defaults,
    name: 'Round Robin',
    overhead: 0,
    jobs: [job('shell', 0, 7, 2), job('editor', 1, 5, 1), job('indexer', 2, 3, 3)],
  },
  {
    ...defaults,
    name: 'Page faults',
    frames: 2,
    jobs: [job('reader', 0, 9)],
    accesses: [
      access(1, 1, 554),
      access(2, 1, 555),
      access(3, 1, 42, 'Write'),
      access(4, 1, 42, 'Execute'),
      access(5, 1, 838),
      access(6, 1, 554),
    ],
  },
  {
    ...defaults,
    name: 'Page replacement',
    frames: 3,
    jobs: [job('trace', 0, 15)],
    accesses: [1, 2, 3, 4, 1, 2, 5, 1, 2, 3, 4, 5].map((vpn, i) => access(i + 1, 1, vpn * 256)),
  },
  {
    ...defaults,
    name: 'Time travel',
    frames: 2,
    tlb: 2,
    jobs: [job('reader', 0, 7, 1, 2, 4), job('worker', 0, 6, 2)],
    accesses: [
      access(1, 1, 42, 'Write'),
      access(2, 2, 42),
      access(3, 1, 43),
      access(4, 2, 298, 'Write'),
      access(5, 1, 42),
      access(6, 2, 298),
    ],
  },
]
export function validate(s: Scenario) {
  const within = (n: number, min: number, max: number) => Number.isInteger(n) && n >= min && n <= max
  if (!within(s.jobs.length, 1, 12)) return 'Use 1–12 jobs to apply a workload. Remove extra jobs first.'
  if (!within(s.quantum, 1, 100) || !within(s.overhead, 0, 20))
    return 'Use a quantum of 1–100 and a switch cost of 0–20 ticks.'
  if (!within(s.frames, 1, 64) || !within(s.tlb, 1, 32)) return 'Use 1–64 frames and 1–32 TLB entries.'
  for (const [index, j] of s.jobs.entries()) {
    if (
      !j.name.trim() ||
      !within(j.arrival, 0, 1000) ||
      !within(j.burst, 1, 100) ||
      !within(j.priority, -99, 99)
    )
      return 'Check P' + (index + 1) + '. Enter a name, arrival 0–1000, burst 1–100 and priority −99 to 99.'
    if (!within(j.ioAfter, 0, j.burst - 1) || (j.ioAfter && !within(j.ioDuration, 1, 100)))
      return 'I/O must start inside the CPU burst and last 1–100 ticks. Set the start to 0 to disable it.'
  }
  for (const [i, r] of s.accesses.entries()) {
    if (!within(r.at, 0, 1000) || !within(r.address, 0, 65535))
      return 'Reference ' + (i + 1) + ' needs a tick from 0 to 1000 and an address from 0 to 65535.'
    if (i && r.at < s.accesses[i - 1].at) return 'Enter memory references in nondecreasing tick order.'
  }
  if (s.accesses.some((a) => !within(a.pid, 1, s.jobs.length)))
    return 'A memory reference needs a removed process.'
}
