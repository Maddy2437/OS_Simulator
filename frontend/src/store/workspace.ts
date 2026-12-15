import { create } from 'zustand'
import type { Capabilities, Mutation, Scenario, State } from '../services/types'
import { service } from '../services/simulation'
import { scenarios, validate } from '../pages/scenarios'

type Workspace = {
  collapsed: boolean
  guide: boolean
  speed: number
  pid: number
  event: number
  session: number
  phase: 'idle' | 'loading' | 'ready' | 'offline'
  caps?: Capabilities
  state?: State
  config?: Scenario
  playing: boolean
  busy: boolean
  error?: string
}
export const useWorkspace = create<Workspace>(() => ({
  collapsed: false,
  guide: false,
  speed: 1,
  pid: 1,
  event: 0,
  session: 0,
  phase: 'idle',
  playing: false,
  busy: false,
}))
export const patch = useWorkspace.setState
const get = useWorkspace.getState
let revision = 0
export const message = (e: unknown) => (e instanceof Error ? e.message : String(e))
export async function initialize() {
  if (get().phase !== 'idle') return
  patch({ phase: 'loading' })
  try {
    const caps = await service.initialize()
    patch({ caps })
    await load(scenarios[0], 24)
  } catch (e) {
    patch({ phase: 'offline', error: message(e) })
  }
}

export async function load(config: Scenario, preview = 0) {
  const error = validate(config)
  if (error) {
    patch({ error })
    return
  }
  const previous = get()
  if (previous.phase === 'loading' && previous.config) return
  const token = ++revision
  patch({ state: undefined, phase: 'loading', playing: false, busy: false, error: undefined })
  try {
    const state = await service.loadScenario(config, preview)
    if (token === revision)
      patch({ state, config, phase: 'ready', pid: 1, event: 0, session: previous.session + 1 })
  } catch (e) {
    if (token === revision) await recover(token, e, !!previous.state)
  }
}
// A command queued ahead of a rejected seek/load may have advanced the
// engine. Read its authoritative cursor before re-enabling the controls.
async function recover(token: number, error: unknown, hasSession = true) {
  const state = hasSession ? await service.getCurrentState().catch(() => undefined) : undefined
  if (token === revision)
    patch({ state, playing: false, phase: state ? 'ready' : 'offline', error: message(error) })
}
export function pause() {
  service.pause()
  patch({ playing: false })
}
export async function play(finish = false) {
  if (!get().state || get().busy || get().playing) return
  const token = ++revision
  patch({ playing: true, error: undefined })
  try {
    await service.run(
      (state) => {
        if (token === revision) patch({ state })
      },
      () => (finish ? 0 : get().speed),
    )
  } catch (e) {
    if (token === revision) await recover(token, e)
  } finally {
    if (token === revision) patch({ playing: false })
  }
}
export async function act(command: Mutation) {
  if (!get().state || (get().busy && command.op !== 'seek')) return
  pause()
  const token = ++revision
  patch({ busy: true, error: undefined })
  try {
    const state = await service.execute(command)
    if (token === revision) {
      const changed = state.branch !== get().state?.branch
      patch({ state, ...(changed ? { pid: 1, event: 0 } : {}) })
    }
  } catch (e) {
    if (token === revision) await recover(token, e)
  } finally {
    if (token === revision) patch({ busy: false })
  }
}
export function inspect(pid: number) {
  patch({ pid })
  location.hash = 'processes'
}
export const useStateView = () => useWorkspace((s) => s.state!)
export const useConfig = () => useWorkspace((s) => s.config!)
export const useCaps = () => useWorkspace((s) => s.caps!)
