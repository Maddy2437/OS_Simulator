// @vitest-environment jsdom
import { afterAll, afterEach, beforeAll, beforeEach, expect, test, vi } from 'vitest'
import { act as flush, cleanup, fireEvent, render, screen, within } from '@testing-library/react'
import userEvent from '@testing-library/user-event'
import { App } from '../src/App'
import { act as command, patch, useWorkspace } from '../src/store/workspace'
import { service as live, SimulationService } from '../src/services/simulation'
import { scenarios, job } from '../src/pages/scenarios'
import { createSession } from './wasm'
import type { Session, State, Capabilities } from '../src/services/types'

let native: Session
let caps: Capabilities
let state: State
beforeAll(async () => {
  native = await createSession()
  const service = new SimulationService(async (cmd) => native.request(cmd.op, cmd))
  caps = await service.initialize()
  state = await service.loadScenario(scenarios[0], 24)
  vi.spyOn(window, 'scrollTo').mockImplementation(() => {})
})
afterAll(() => native?.delete())
beforeEach(() => {
  history.replaceState(null, '', '#overview')
  patch({
    ...useWorkspace.getInitialState(),
    phase: 'ready',
    config: scenarios[0],
    state,
    caps,
    error: undefined,
  })
})
afterEach(cleanup)
function view(hash: string) {
  history.replaceState(null, '', '#' + hash)
  render(<App />)
}
test('navigation follows the workspace links', async () => {
  view('overview')
  const nav = screen.getByRole('navigation')
  await userEvent.click(within(nav).getByText('Process Explorer'))
  expect(await screen.findByRole('heading', { name: 'Process table' })).toBeTruthy()
})
test('process selection reveals the correct PCB and execution', async () => {
  view('processes')
  await userEvent.click(screen.getByRole('button', { name: 'Inspect P2 renderer' }))
  expect(screen.getByRole('heading', { name: 'P2 · renderer' })).toBeTruthy()
  expect(screen.getByText('State transitions')).toBeTruthy()
  expect(screen.getByText('CPU execution')).toBeTruthy()
})
test('workload validates RR and hides the quantum for other policies', () => {
  view('scheduling')
  fireEvent.change(screen.getByLabelText('Quantum'), { target: { value: '0' } })
  expect(screen.getByRole('alert').textContent).toContain('quantum')
  expect(screen.getByRole('button', { name: 'Apply workload' }).hasAttribute('disabled')).toBe(true)
  fireEvent.change(screen.getByLabelText('Quantum'), { target: { value: '3' } })
  fireEvent.change(screen.getByLabelText('Scheduling algorithm'), { target: { value: 'sjf' } })
  expect(screen.queryByLabelText('Quantum')).toBeNull()
})
test('chart widths and keyboard detail use exact engine intervals', () => {
  view('overview')
  const bar = screen.getByRole('button', { name: 'P1 · [0, 3) · 3 ticks' })
  expect(bar.style.width).toBe('12.5%')
  fireEvent.focus(bar)
  expect(screen.getByText('P1 · [0, 3) · 3 ticks')).toBeTruthy()
  expect(screen.getAllByRole('button', { name: /Switch P/ })).toHaveLength(6)
})
test('memory displays physical ownership and reserved permissions', () => {
  view('memory')
  expect(screen.getByRole('button', { name: /Frame 0 · P1 · VPN 0 · dirty/ })).toBeTruthy()
  expect(screen.getAllByText('R W -').length).toBeGreaterThan(0)
  expect(screen.getByLabelText('Virtual byte address')).toBeTruthy()
})
test('combined event filters and sequence sorting', () => {
  view('events')
  fireEvent.change(screen.getByLabelText('Process ID'), { target: { value: 'P2' } })
  fireEvent.change(screen.getByLabelText('Event type'), { target: { value: 'MemoryAccess' } })
  fireEvent.change(screen.getByLabelText('From tick'), { target: { value: '24' } })
  fireEvent.change(screen.getByLabelText('Order'), { target: { value: 'reverse' } })
  expect(screen.getAllByRole('row')).toHaveLength(2)
  expect(screen.getByRole('table').textContent).toContain('physical 1320')
  fireEvent.change(screen.getByLabelText('To tick'), { target: { value: '1' } })
  expect(screen.getByText('No events match these filters.')).toBeTruthy()
})
test('debugger uses execution positions and validates seeks', () => {
  view('debugger')
  expect(screen.getByRole('slider').getAttribute('max')).toBe(String(state.position))
  fireEvent.change(screen.getByLabelText('Event position'), { target: { value: '300' } })
  expect(screen.getByRole('button', { name: 'Seek event' }).hasAttribute('disabled')).toBe(true)
  expect(screen.getByRole('button', { name: 'Create checkpoint' })).toBeTruthy()
})
test('empty and offline states do not expose stale metrics', () => {
  patch({ state: undefined, phase: 'offline', error: 'Module unavailable' })
  view('overview')
  expect(screen.getByRole('alert').textContent).toContain('Module unavailable')
  expect(screen.queryByText('75%')).toBeNull()
  expect(screen.getByRole('button', { name: 'Play' }).hasAttribute('disabled')).toBe(true)
})
test('capability flags suppress unsupported inspection', () => {
  patch({ caps: { ...caps, memory: false } })
  view('memory')
  expect(screen.getByText(/does not support/)).toBeTruthy()
  expect(screen.queryByText('Translate')).toBeNull()
})

test('the trace editor validates event order before changing sessions', async () => {
  view('scheduling')
  fireEvent.click(screen.getByText(/Timed memory references/))
  fireEvent.change(screen.getByLabelText('Reference tick 1'), { target: { value: '99' } })
  expect(screen.getByRole('alert').textContent).toContain('tick order')
  fireEvent.change(screen.getByLabelText('Reference tick 1'), { target: { value: '1' } })
  fireEvent.click(screen.getByText('Add reference'))
  expect(screen.getByLabelText('Reference address 31')).toBeTruthy()
  expect(screen.queryByRole('alert')).toBeNull()
})

test('changing an address invalidates a late translation', async () => {
  view('memory')
  const response = native.request('probe', { op: 'probe', pid: 1, address: 42, access: 'Read' })
  if (!response.ok || !('vpn' in response.value)) throw new Error('probe failed')
  const spy = vi.spyOn(live, 'probe').mockResolvedValueOnce(response.value)
  try {
    await flush(async () => {
      fireEvent.click(screen.getByText('Translate'))
      fireEvent.change(screen.getByLabelText('Virtual byte address'), { target: { value: '256' } })
    })
    expect(spy).toHaveBeenCalledOnce()
    expect(screen.queryByText('Physical address')).toBeNull()
  } finally {
    spy.mockRestore()
  }
})

test('a late comparison cannot label different checkpoints', async () => {
  view('debugger')
  const spy = vi.spyOn(live, 'diff').mockResolvedValueOnce({ identical: true, rows: [] })
  try {
    await flush(async () => {
      fireEvent.click(screen.getByText('Compare states'))
      fireEvent.change(screen.getByLabelText('Before'), { target: { value: '2' } })
    })
    expect(spy).toHaveBeenCalledOnce()
    expect(screen.queryByText('Identical simulation states.')).toBeNull()
  } finally {
    spy.mockRestore()
  }
})

test('rejected overlapping seek resynchronizes to the completed native step', async () => {
  const isolated = new SimulationService(async (cmd) => native.request(cmd.op, cmd))
  await isolated.loadScenario(scenarios[0], 24)
  const send = vi.spyOn(live, 'execute').mockImplementation((cmd) => isolated.execute(cmd))
  try {
    await Promise.all([command({ op: 'advance', steps: 1 }), command({ op: 'seek', position: 99999 })])
    const w = useWorkspace.getState()
    expect(w.state?.position).toBe(268)
    expect(w.state).toEqual(await isolated.getCurrentState())
    expect(w.error).toMatch(/beyond recorded history/)
    expect(w.busy).toBe(false)
  } finally {
    send.mockRestore()
  }
})

test('a redirected switch names the actual next CPU owner and the original reservation', async () => {
  const config = {
    ...scenarios[2],
    algorithm: 'srtf' as const,
    overhead: 3,
    jobs: [job('short', 0, 1), job('long', 0, 10), job('arrival', 2, 2)],
  }
  const service = new SimulationService(async (cmd) => native.request(cmd.op, cmd))
  await service.loadScenario(config)
  const end = await service.run()
  expect(end.segments[1]).toMatchObject({ from: 1, reserved: 2, start: 1, end: 4 })
  expect(end.segments[2].pid).toBe(3)
  patch({ config, state: end })
  view('scheduling')
  const bar = screen.getByRole('button', { name: /Switch P1/ })
  expect(bar.title).toContain('Switch P1 → P3 (reserved P2)')
  fireEvent.focus(bar)
  expect(screen.getByText(bar.title)).toBeTruthy()
})

test('the editor follows added jobs when rewinding across a fork', async () => {
  const config = scenarios[6]
  const service = new SimulationService(async (cmd) => native.request(cmd.op, cmd))
  await service.loadScenario(config)
  await service.execute({ op: 'advance', steps: 42 })
  const fork = await service.execute({ op: 'fork', name: 'third job', burst: 3 })
  patch({ config, state: fork })
  view('scheduling')
  expect(fork.processes).toHaveLength(3)
  expect(screen.queryByLabelText('burst P3')).not.toBeNull()
  expect((screen.getByLabelText('arrival P3') as HTMLInputElement).value).toBe('3')
  const earlier = await service.seek(41)
  flush(() => patch({ state: earlier }))
  expect(screen.queryByLabelText('burst P3')).toBeNull()
  const later = await service.seek(42)
  flush(() => patch({ state: later }))
  expect((screen.getByLabelText('burst P3') as HTMLInputElement).value).toBe('3')
})
