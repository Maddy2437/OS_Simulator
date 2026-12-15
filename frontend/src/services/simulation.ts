import type {
  Capabilities,
  Command,
  Diff,
  EventRow,
  Mutation,
  PagingResult,
  Probe,
  Reference,
  Reply,
  Request,
  Response,
  Result,
  Scenario,
  ScheduleResult,
  State,
} from './types'

export class SimulationError extends Error {
  constructor(
    readonly code: string,
    message: string,
  ) {
    super(message)
  }
}

type Send = (command: Command) => Promise<Reply>
function workerTransport(): Send {
  const worker = new Worker(new URL('./engine.worker.ts', import.meta.url), { type: 'module' })
  const url = new URL('engine/kernelx.mjs', document.baseURI).href
  let sequence = 0
  const pending = new Map<number, (reply: Reply) => void>()
  let failure: Reply | undefined
  worker.onmessage = ({ data }: MessageEvent<Response>) => {
    pending.get(data.id)?.(data.reply)
    pending.delete(data.id)
  }
  worker.onerror = () => {
    failure = { ok: false, code: 'LOAD', message: 'Simulation worker failed. Reload to reconnect.' }
    for (const resolve of pending.values()) resolve(failure)
    pending.clear()
  }
  return (command) =>
    new Promise((resolve) => {
      if (failure) return resolve(failure)
      const id = ++sequence
      pending.set(id, resolve)
      worker.postMessage({ id, url, command } satisfies Request)
    })
}

export class SimulationService {
  private send?: Send
  private scenario?: Scenario
  private history: EventRow[] = []
  private generation = 0
  private serial: Promise<unknown> = Promise.resolve()
  constructor(send?: Send) {
    this.send = send
  }

  // Serialize transport and delta application even if the UI replaces an in-flight scenario.
  private request<T extends Result>(command: Command): Promise<T> {
    const work = this.serial.then(async () => {
      this.send ??= workerTransport()
      const reply = await this.send(command)
      if (!reply.ok) throw new SimulationError(reply.code, reply.message)
      return reply.value as T
    })
    this.serial = work.catch(() => undefined)
    return work
  }
  async initialize() {
    const caps = await this.getCapabilities()
    if (caps.version !== 1) throw new SimulationError('VERSION', 'Incompatible engine. Rebuild WebAssembly.')
    return caps
  }
  getCapabilities() {
    return this.request<Capabilities>({ op: 'capabilities' })
  }
  async execute(command: Mutation): Promise<State> {
    const { offset, ...state } = await this.request<State & { offset: number }>(command)
    if (!offset) this.history = state.events
    else if (offset !== this.history.length)
      throw new SimulationError('SYNC', 'History out of sync. Reset the scenario.')
    else if (state.events.length) this.history = this.history.concat(state.events)
    if (command.op === 'load') this.scenario = command.scenario
    return { ...state, events: this.history }
  }
  loadScenario(scenario: Scenario, preview = 0) {
    this.pause()
    return this.execute({ op: 'load', scenario, preview })
  }
  reset() {
    if (!this.scenario) throw new SimulationError('EMPTY', 'Load a scenario first.')
    return this.loadScenario(this.scenario)
  }
  getCurrentState() {
    return this.execute({ op: 'state' })
  }
  getEventHistory() {
    return this.history
  }
  stepForward() {
    return this.execute({ op: 'advance', steps: 1 })
  }
  stepBackward() {
    return this.execute({ op: 'back' })
  }
  seek(position: number) {
    return this.execute({ op: 'seek', position })
  }
  createCheckpoint() {
    return this.execute({ op: 'checkpoint' })
  }
  restore(id: number) {
    return this.execute({ op: 'restore', id })
  }
  compare() {
    return this.request<ScheduleResult[]>({ op: 'compare' })
  }
  belady() {
    return this.request<PagingResult[]>({ op: 'belady' })
  }
  probe(args: Probe) {
    return this.request<Reference>({ op: 'probe', ...args })
  }
  diff(a: number, b: number) {
    return this.request<Diff>({ op: 'diff', a, b })
  }

  // Each native step returns at a paused event boundary. Pacing controls only the next request.
  pause() {
    this.generation++
  }
  async run(update?: (state: State) => void, speed = () => 0) {
    const token = ++this.generation
    let state: State
    do {
      const rate = speed()
      state = await this.execute({ op: 'advance', steps: rate ? Math.max(1, Math.round(rate * 3)) : 512 })
      update?.(state)
      if (!state.pending || token !== this.generation) break
      if (rate) await new Promise((resolve) => setTimeout(resolve, 150))
    } while (token === this.generation)
    return state
  }
}
export const service = new SimulationService()
