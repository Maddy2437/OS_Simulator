// Node 24. Import the same compiled ES module as the production worker.
import { readFileSync } from 'node:fs'
import { resolve } from 'node:path'
import { pathToFileURL } from 'node:url'
import assert from 'node:assert/strict'
import { scenarios, job } from '../src/pages/scenarios.ts'

const dir = resolve(process.argv[2] ?? 'dist', 'engine')
const bytes = readFileSync(resolve(dir, 'kernelx.wasm'))
const start = performance.now()
const factory = (await import(pathToFileURL(resolve(dir, 'kernelx.mjs')))).default
const module = await factory({ wasmBinary: bytes })
console.log('module import + initialization ms', (performance.now() - start).toFixed(3))
const large = {
  ...scenarios[3],
  quantum: 1,
  overhead: 1,
  jobs: Array.from({ length: 12 }, (_, i) => job('job' + i, i < 3 ? i : 0, 100)),
}
for (const [scenario, ticks] of [
  [scenarios[6], 17],
  [large, 2399],
]) {
  const samples = []
  for (let i = 0; i < 6; i++) {
    const session = new module.Session()
    const call = (op, data) => {
      const reply = session.request(op, data)
      assert.ok(reply.ok, reply.message)
      return reply.value
    }
    try {
      const t = performance.now()
      let state = call('load', { scenario, preview: 0 })
      let size = 0
      let position = 0
      while (state.pending) {
        state = call('advance', { steps: 512 })
        assert.equal(state.offset, position)
        position += state.events.length
        assert.equal(position, state.position)
        size += state.events.length
      }
      if (i) samples.push(performance.now() - t)
      assert.equal(state.time, ticks)
      assert.equal(state.memory.occupied, 0)
      if (i === 5)
        console.log(
          'jobs',
          scenario.jobs.length,
          'events',
          size,
          'median ms',
          samples.sort((a, b) => a - b)[2].toFixed(3),
          'full view JSON bytes',
          Buffer.byteLength(JSON.stringify(call('state', {}))),
        )
    } finally {
      session.delete()
    }
  }
}
