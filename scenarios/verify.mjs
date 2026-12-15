// Execute the UI's exact inputs using the built module. Requires Node 24.
import assert from 'node:assert/strict'
import { readFileSync } from 'node:fs'
import factory from '../frontend/dist/engine/kernelx.mjs'
import { scenarios } from '../frontend/src/pages/scenarios.ts'

const module = await factory({
  wasmBinary: readFileSync(new URL('../frontend/dist/engine/kernelx.wasm', import.meta.url)),
})
const checks = {
  'Process lifecycle': [40, 18, 15, 3, 0],
  'Scheduling comparison': [40, 18, 18, 3, 0],
  'Round Robin': [72, 15, 15, 8, 0],
  'Page faults': [98, 9, 9, 0, 4],
  'Page replacement': [183, 15, 15, 0, 9],
  'Time travel': [117, 17, 13, 4, 4],
  'Mixed workload': [415, 64, 47, 17, 17],
}
assert.deepEqual(new Set(scenarios.map((s) => s.name)), new Set(Object.keys(checks)))
for (const scenario of scenarios) {
  const session = new module.Session()
  function call(op, args = {}) {
    const r = session.request(op, args)
    assert.ok(r.ok, r.message)
    return r.value
  }
  function finish() {
    let view = call('state')
    while (view.pending) view = call('advance', { steps: 512 })
    return call('state')
  }
  try {
    const mixed = scenario.name === 'Mixed workload'
    const initial = call('load', { scenario, preview: mixed ? 24 : 0 })
    if (mixed) {
      assert.equal(initial.position, 267)
      assert.equal(initial.metrics.cpu, 18)
      assert.equal(call('probe', { pid: 2, address: 552, access: 'Read' }).physical, 1320)
    }
    const saved = call('checkpoint').checkpoints.at(-1).id
    const end = finish()
    const { position, time, metrics: m, memory: v } = end
    assert.deepEqual([position, time, m.cpu, m.switches, v.faults], checks[scenario.name])
    assert.equal(m.completed, scenario.jobs.length)
    assert.equal(v.occupied, 0)
    assert.equal(end.events.length, position)
    assert.equal(new Set(end.events.map((e) => e.sequence)).size, position)
    assert.equal(v.references.length, scenario.accesses.length)
    if (scenario.name === 'Process lifecycle') {
      assert.deepEqual(
        end.processes[0].transitions.map((t) => t.at),
        [0, 0, 2, 5, 14, 18],
      )
    }
    if (scenario.name === 'Scheduling comparison') {
      const rows = call('compare')
      assert.deepEqual(
        rows.map((r) => [r.waiting, r.turnaround, r.response, r.utilization]),
        [
          [5.75, 10.25, 5.75, 100],
          [4, 8.5, 4, 100],
          [3.5, 8, 2.25, 100],
          [7.25, 11.75, 2, 100],
          [5.75, 10.25, 5.75, 100],
          [6.5, 11, 3.75, 100],
        ],
      )
    }
    if (scenario.name === 'Round Robin') {
      assert.deepEqual(
        end.segments.map((s) => s.pid),
        [1, 2, 3, 1, 2, 3, 1, 2, 1],
      )
    }
    if (scenario.name === 'Page faults') {
      assert.deepEqual(
        v.references.map((r) => r.physical),
        [42, 43, 298, null, 70, 298],
      )
      assert.equal(v.references[3].status, 'PermissionDenied')
      assert.equal(v.writes, 1)
    }
    if (scenario.name === 'Page replacement') {
      assert.deepEqual(
        call('belady').map((r) => r.faults),
        [9, 10, 7, 10, 8, 6],
      )
    }
    if (scenario.name === 'Time travel') {
      assert.equal(call('seek', { position: 42 }).memory.writes, 0)
      assert.equal(call('advance', { steps: 1 }).memory.writes, 1)
      assert.equal(call('back').memory.writes, 0)
    }
    call('restore', { id: saved })
    assert.deepEqual(finish(), end)
    if (process.argv.includes('--events')) {
      if (scenario.name === 'Time travel') console.log(JSON.stringify(end.events))
      continue
    }
    console.log(scenario.name, {
      position,
      time,
      cpu: m.cpu,
      switches: m.switches,
      faults: v.faults,
      hits: v.hits,
      misses: v.misses,
    })
  } finally {
    session.delete()
  }
}
