import { afterAll, beforeAll, expect, test } from 'vitest'
import { SimulationService } from '../src/services/simulation'
import { scenarios, job } from '../src/pages/scenarios'
import { createSession } from './wasm'
import type { Session } from '../src/services/types'

let native: Session
let service: SimulationService
const debug = scenarios[6]
beforeAll(async () => {
  native = await createSession()
  service = new SimulationService(async (cmd) => native.request(cmd.op, cmd))
})
afterAll(() => native?.delete())

test('advertises the compiled engine and rejects commands before loading', async () => {
  expect((await service.initialize()).algorithms).toHaveLength(6)
  await expect(service.stepForward()).rejects.toMatchObject({ code: 'INVALID_INPUT' })
})
test('real native position, play, pause, observation and reset', async () => {
  const first = await service.loadScenario(debug)
  expect(first).toMatchObject({ position: 0, time: 0, events: [], running: null })
  const next = await service.stepForward()
  expect(next.events[0]).toMatchObject({ position: 1, sequence: 1, type: 'ProcessCreated', time: 0, pid: 1 })
  expect(
    await service.run(
      () => service.pause(),
      () => 1,
    ),
  ).toMatchObject({ position: 4, status: 'Paused' })
  const end = await service.run()
  expect(end).toMatchObject({
    position: 117,
    time: 17,
    pending: 0,
    status: 'Completed',
    memory: { hits: 2, misses: 4, faults: 4, writes: 1, evictions: 2 },
  })
  expect(await service.getCurrentState()).toEqual(end)
  expect(service.getEventHistory()).toEqual(end.events)
  expect(await service.reset()).toEqual(first)
  expect(service.getEventHistory()).toEqual([])
})
test('undoes a dirty eviction, restores a checkpoint, compares and reproduces Day 7', async () => {
  await service.loadScenario(debug)
  const final = await service.run()
  const before = await service.execute({ op: 'time', time: 3 })
  expect(before).toMatchObject({ position: 42, memory: { occupied: 2, writes: 0 } })
  const a = (await service.createCheckpoint()).checkpoints.at(-1)!.id
  const after = await service.stepForward()
  expect(after).toMatchObject({ time: 4, position: 43, memory: { writes: 1, evictions: 1 } })
  const b = (await service.createCheckpoint()).checkpoints.at(-1)!.id
  const diff = await service.diff(a, b)
  expect(diff.rows).toContainEqual({ label: 'Page faults', before: 2, after: 3 })
  expect(diff.rows.some((r) => r.label.startsWith('TLB P'))).toBe(true)
  expect((await service.stepBackward()).memory).toEqual(before.memory)
  expect((await service.restore(b)).memory).toEqual(after.memory)
  expect((await service.restore(a)).processes).toEqual(before.processes)
  const replay = await service.run()
  expect(replay).toEqual({ ...final, checkpoints: replay.checkpoints })
})
test('new branch has its own history and switching restores the original', async () => {
  await service.loadScenario(debug)
  const original = await service.run()
  await service.seek(42)
  await service.execute({ op: 'fork', name: 'extra job', burst: 3 })
  expect(await service.run()).toMatchObject({ position: 134, time: 23, branch: 2 })
  const restored = await service.execute({ op: 'select', id: 1 })
  expect(restored.events).toEqual(original.events)
  expect(restored.processes).toEqual(original.processes)
})
test('translation probe preserves cache, counters, history and dirty flags', async () => {
  await service.loadScenario(debug)
  const before = await service.execute({ op: 'advance', steps: 42 })
  for (const [pid, physical] of [
    [1, 42],
    [2, 298],
  ]) {
    expect(await service.probe({ pid, address: 42, access: 'Read' })).toMatchObject({
      physical,
      offset: 42,
      tlb: 'Hit',
    })
  }
  expect(await service.probe({ pid: 1, address: 42, access: 'Execute' })).toMatchObject({
    physical: null,
    status: 'PermissionDenied',
  })
  expect(await service.probe({ pid: 1, address: 65536, access: 'Read' })).toMatchObject({
    physical: null,
    status: 'InvalidAddress',
  })
  expect(await service.getCurrentState()).toEqual(before)
})
test('separate workload comparisons return expected native values', async () => {
  const state = await service.loadScenario(scenarios[2])
  const runs = await service.compare()
  expect(runs).toHaveLength(6)
  expect(runs.find((r) => r.algorithm === 'srtf')).toMatchObject({ waiting: 3.5, elapsed: 18 })
  expect((await service.belady()).map((r) => r.faults)).toEqual([9, 10, 7, 10, 8, 6])
  expect(await service.getCurrentState()).toEqual(state)
})
test('validation errors preserve the active session', async () => {
  const before = await service.loadScenario(debug)
  await expect(service.loadScenario({ ...debug, quantum: 0 })).rejects.toMatchObject({
    code: 'INVALID_INPUT',
  })
  await expect(service.seek(500)).rejects.toMatchObject({ code: 'INVALID_INPUT' })
  expect(await service.getCurrentState()).toEqual(before)
})
test('every built-in workload and policy supports observation at each event', async () => {
  for (const scenario of scenarios)
    for (const policy of (await service.getCapabilities()).policies) {
      let s = await service.loadScenario({ ...scenario, policy })
      while (s.pending) {
        const old = s
        s = await service.stepForward()
        expect(s.position).toBe(old.position + 1)
        expect(s.time).toBeGreaterThanOrEqual(old.time)
        expect(s.events).toHaveLength(s.position)
        expect(s.processes.filter((p) => p.state === 'Running').length).toBeLessThanOrEqual(1)
        expect(s.memory.free + s.memory.occupied).toBe(s.memory.total)
        expect(s.metrics.cpu + s.metrics.switching + s.metrics.idle).toBe(s.time)
      }
      expect(s.memory.frames).toHaveLength(0)
      expect(s.memory.tlb).toHaveLength(0)
    }
}, 30000)
test('long workload spans batches and retains every event once', async () => {
  await service.loadScenario({
    ...debug,
    quantum: 1,
    jobs: Array.from({ length: 6 }, (_, i) => job('job' + i, i, 40)),
  })
  const end = await service.run()
  expect(end.events.length).toBeGreaterThan(512)
  expect(end.events.every((r, i) => r.position === i + 1)).toBe(true)
  expect(end.metrics.cpu).toBe(240)
  expect(end.metrics.completed).toBe(6)
})

test('custom references are replayed including permission faults and context switches', async () => {
  const s = {
    ...scenarios[2],
    overhead: 1,
    jobs: [job('a', 2, 3), job('b', 3, 2)],
    accesses: [
      { pid: 1, at: 2, address: 555, access: 'Write' as const },
      { pid: 1, at: 3, address: 555, access: 'Execute' as const },
    ],
  }
  await service.loadScenario(s)
  const end = await service.run()
  expect(end.segments.map((x) => x.kind)).toEqual(['Idle', 'CPU', 'Switch', 'CPU'])
  expect(end.memory.references[0]).toMatchObject({ physical: 43, vpn: 2, offset: 43 })
  expect(end.memory.references[1]).toMatchObject({ physical: null, status: 'PermissionDenied' })
  expect(end.events.filter((e) => e.type === 'PermissionViolation')).toHaveLength(1)
  await service.seek(0)
  expect((await service.run()).events).toEqual(end.events)
})

test('back-to-back replacement supersedes a running scenario', async () => {
  await service.loadScenario(scenarios[0])
  const run = service.run(undefined, () => 2)
  const fresh = service.loadScenario(debug)
  await run
  const loaded = await fresh
  expect(await service.getCurrentState()).toEqual(loaded)
  expect(service.getEventHistory()).toHaveLength(0)
})

test('malformed loads report input errors without replacing the active session', async () => {
  const original = await service.loadScenario(debug, 3)
  for (const scenario of [
    undefined,
    null,
    { ...debug, jobs: [null] },
    { ...debug, accesses: {} },
    { ...debug, accesses: [null] },
  ]) {
    const request = { op: 'load' as const, preview: 0, scenario: scenario as unknown as typeof debug }
    expect(native.request('load', request)).toMatchObject({ ok: false, code: 'INVALID_INPUT' })
    expect(await service.getCurrentState()).toEqual(original)
  }
})

test('a fresh module has no state or history from another session', async () => {
  const second = await createSession()
  try {
    const isolated = new SimulationService(async (cmd) => second.request(cmd.op, cmd))
    await expect(isolated.getCurrentState()).rejects.toMatchObject({ code: 'INVALID_INPUT' })
    await isolated.loadScenario(scenarios[4])
    const final = await isolated.run()
    expect(final.processes).toHaveLength(1)
    expect(final.events.every((e) => !e.pid || e.pid === 1)).toBe(true)
    expect(final.branches).toHaveLength(1)
    expect(final.memory.occupied).toBe(0)
  } finally {
    second.delete()
  }
})

test('same-tick notification checkpoints expose distinct cursors and queue sizes', async () => {
  await service.loadScenario(debug)
  const first = await service.execute({ op: 'advance', steps: 43 })
  const a = (await service.createCheckpoint()).checkpoints.at(-1)!.id
  const next = await service.stepForward()
  const b = (await service.createCheckpoint()).checkpoints.at(-1)!.id
  expect(next.time).toBe(first.time)
  expect(next.pending).toBe(first.pending - 1)
  const diff = await service.diff(a, b)
  expect(diff.identical).toBe(false)
  expect(diff.rows).toContainEqual({ label: 'Executed events', before: 43, after: 44 })
  expect(diff.rows).toContainEqual({ label: 'Pending events', before: first.pending, after: next.pending })
})
