import { useInspection } from '../hooks/useInspection'
import { memo, useState } from 'react'
import { Activity, ChartColumn, Plus, Settings2, Trash2 } from 'lucide-react'
import { Gantt } from '../components/Gantt'
import { Panel, percent, Pid, Stats, Table } from '../components/common'
import { algorithms, type Algorithm, type Job, type Scenario, type ScheduleResult } from '../services/types'
import { service } from '../services/simulation'
import { load, useCaps, useConfig, useStateView, useWorkspace } from '../store/workspace'
import { job, validate } from './scenarios'
import { Decisions } from './Overview'

function TraceEditor({ config, change }: { config: Scenario; change: (ops: Scenario['accesses']) => void }) {
  const rows = config.accesses
  const edit = (index: number, fields: Partial<(typeof rows)[number]>) =>
    change(rows.map((r, i) => (i === index ? { ...r, ...fields } : r)))
  return (
    <details className="inset trace">
      <summary>Timed memory references ({rows.length})</summary>
      <p>
        The engine reserves the referenced pages with read and write access. Requests run in tick order, even
        when the process is off the CPU.
      </p>
      {rows.length > 0 && (
        <Table headers={['Tick', 'Process', 'Virtual address', 'Access', 'Remove']}>
          {rows.map((r, i) => (
            <tr key={i}>
              <td>
                <input
                  aria-label={'Reference tick ' + (i + 1)}
                  type="number"
                  value={Number.isNaN(r.at) ? '' : r.at}
                  onChange={(e) => edit(i, { at: e.target.valueAsNumber })}
                />
              </td>
              <td>
                <select
                  aria-label={'Reference process ' + (i + 1)}
                  value={r.pid}
                  onChange={(e) => edit(i, { pid: +e.target.value })}
                >
                  {config.jobs.map((_, k) => (
                    <option key={k} value={k + 1}>
                      P{k + 1}
                    </option>
                  ))}
                </select>
              </td>
              <td>
                <input
                  aria-label={'Reference address ' + (i + 1)}
                  type="number"
                  value={Number.isNaN(r.address) ? '' : r.address}
                  onChange={(e) => edit(i, { address: e.target.valueAsNumber })}
                />
              </td>
              <td>
                <select
                  aria-label={'Reference access ' + (i + 1)}
                  value={r.access}
                  onChange={(e) => edit(i, { access: e.target.value as typeof r.access })}
                >
                  {['Read', 'Write', 'Execute'].map((op) => (
                    <option key={op}>{op}</option>
                  ))}
                </select>
              </td>
              <td>
                <button
                  className="icon"
                  aria-label={'Remove reference ' + (i + 1)}
                  onClick={() => change(rows.filter((_, k) => k !== i))}
                >
                  <Trash2 />
                </button>
              </td>
            </tr>
          ))}
        </Table>
      )}
      <button
        className="secondary"
        disabled={rows.length >= 100}
        onClick={() =>
          change([
            ...rows,
            { pid: 1, at: Math.min(1000, (rows.at(-1)?.at ?? 0) + 1), address: 42, access: 'Read' },
          ])
        }
      >
        <Plus />
        Add reference
      </button>
    </details>
  )
}
const Configuration = memo(function Configuration() {
  const original = useConfig(),
    caps = useCaps()
  // Branch edits append CPU-only jobs. Keep the original I/O plans for the other rows.
  const [config, set] = useState<Scenario>(() => {
    const extra = useWorkspace.getState().state!.processes.slice(original.jobs.length)
    if (!extra.length) return original
    const jobs = original.jobs.concat(extra.map((p) => job(p.name, p.arrival, p.burst, p.priority)))
    return { ...original, jobs }
  })
  const update = (edits: Partial<Scenario>) => set({ ...config, ...edits })
  const edit = (i: number, edits: Partial<Job>) =>
    update({ jobs: config.jobs.map((j, k) => (k === i ? { ...j, ...edits } : j)) })
  const error = validate(config)
  const numberField = (
    key: 'quantum' | 'overhead' | 'frames' | 'tlb',
    label: string,
    min: number,
    max: number,
  ) => (
    <label>
      {label}
      <input
        type="number"
        min={min}
        max={max}
        value={Number.isNaN(config[key]) ? '' : config[key]}
        onChange={(e) => update({ [key]: e.target.valueAsNumber })}
      />
    </label>
  )
  return (
    <div id="configuration">
      <Panel
        title="Workload configuration"
        icon={Settings2}
        actions={
          <button
            className="secondary"
            disabled={config.jobs.length >= 12}
            onClick={() => update({ jobs: [...config.jobs, job('job' + (config.jobs.length + 1), 0, 5)] })}
          >
            <Plus />
            Add process
          </button>
        }
      >
        <div className="form row">
          <label>
            Scheduling algorithm
            <select
              value={config.algorithm}
              onChange={(e) =>
                update({
                  algorithm: e.target.value as Algorithm,
                  quantum:
                    config.quantum >= 1 && config.quantum <= 100 && Number.isInteger(config.quantum)
                      ? config.quantum
                      : original.quantum,
                })
              }
            >
              {caps.algorithms.map((a) => (
                <option key={a} value={a}>
                  {algorithms[a]}
                </option>
              ))}
            </select>
          </label>
          {config.algorithm === 'rr' && numberField('quantum', 'Quantum', 1, 100)}
          {numberField('overhead', 'Switch cost', 0, 20)}
          {caps.memory && (
            <>
              <label>
                Replacement
                <select
                  value={config.policy}
                  onChange={(e) => update({ policy: e.target.value as Scenario['policy'] })}
                >
                  {caps.policies.map((p) => (
                    <option key={p}>{p}</option>
                  ))}
                </select>
              </label>
              {numberField('frames', 'Frames', 1, 64)}
              {numberField('tlb', 'TLB entries', 1, 32)}
            </>
          )}
        </div>
        <Table headers={['PID', 'Name', 'Arrival', 'Burst', 'Priority', 'I/O after', 'I/O length', 'Remove']}>
          {config.jobs.map((p, i) => (
            <tr key={i}>
              <td>
                <Pid id={i + 1} />
              </td>
              <td>
                <input
                  aria-label={'Name P' + (i + 1)}
                  maxLength={16}
                  value={p.name}
                  onChange={(e) => edit(i, { name: e.target.value })}
                />
              </td>
              {(['arrival', 'burst', 'priority', 'ioAfter', 'ioDuration'] as const).map((key) => (
                <td key={key}>
                  <input
                    aria-label={key + ' P' + (i + 1)}
                    type="number"
                    disabled={key === 'ioDuration' && !p.ioAfter}
                    value={Number.isNaN(p[key]) ? '' : p[key]}
                    onChange={(e) => edit(i, { [key]: e.target.valueAsNumber })}
                  />
                </td>
              ))}
              <td>
                <button
                  className="icon"
                  aria-label={'Remove P' + (i + 1)}
                  disabled={config.jobs.length === 1}
                  onClick={() =>
                    update({
                      jobs: config.jobs.filter((_, k) => k !== i),
                      accesses: config.accesses
                        .filter((a) => a.pid !== i + 1)
                        .map((a) => (a.pid > i + 1 ? { ...a, pid: a.pid - 1 } : a)),
                    })
                  }
                >
                  <Trash2 />
                </button>
              </td>
            </tr>
          ))}
        </Table>
        {caps.memory && <TraceEditor config={config} change={(accesses) => update({ accesses })} />}
        <div className="row inset wrap">
          <p>
            Lower priority numbers run first. Set I/O after to 0 to disable blocking.
            <br />
            Applying starts a new session and clears checkpoints. Timed references follow retained processes.
          </p>
          <button
            className="primary push"
            disabled={!!error}
            onClick={() => load({ ...config, name: 'Custom workload' })}
          >
            Apply workload
          </button>
        </div>
        {error && (
          <p role="alert" className="alert">
            {error}
          </p>
        )}
      </Panel>
    </div>
  )
})
export function Scheduling() {
  // Crossing a recorded job insertion changes the comparison inputs, even on the same branch.
  const count = useStateView().processes.length
  return <SchedulingView key={count} />
}
function SchedulingView() {
  const s = useStateView(),
    caps = useCaps(),
    m = s.metrics
  const [rows, set] = useState<ScheduleResult[]>([])
  const { inspect } = useInspection<ScheduleResult[]>(set)
  return (
    <>
      <Configuration />
      <Gantt />
      <Panel
        title="Scheduling metrics"
        icon={ChartColumn}
        actions={
          caps.comparison && (
            <button className="secondary" onClick={() => inspect(service.compare())}>
              Compare algorithms
            </button>
          )
        }
      >
        <Stats
          items={[
            ['CPU utilization', percent(m.utilization)],
            ['Throughput', m.throughput.toFixed(3)],
            ['Switches', m.switches],
            ['Mean wait', m.completed ? m.waiting.toFixed(2) : '—'],
            ['Mean response', m.completed ? m.response.toFixed(2) : '—'],
          ]}
        />
        <Table headers={['PID', 'CPU', 'Blocked', 'Completion', 'Turnaround', 'Waiting', 'Response']}>
          {s.processes.map((p) => (
            <tr key={p.pid}>
              <td>
                <Pid id={p.pid} />
              </td>
              <td>{p.cpu}</td>
              <td>{p.blocked}</td>
              <td>{p.completion ?? '—'}</td>
              <td>{p.turnaround ?? '—'}</td>
              <td>{p.waiting}</td>
              <td>{p.response ?? '—'}</td>
            </tr>
          ))}
        </Table>
      </Panel>
      {!!rows.length && (
        <Panel title="Independent runs · applied jobs">
          <Table
            headers={[
              'Policy',
              'Mean wait',
              'Mean turnaround',
              'Mean response',
              'CPU',
              'Jobs / tick',
              'Switches',
              'Ticks',
            ]}
          >
            {rows.map((r) => (
              <tr key={r.algorithm}>
                <td>{algorithms[r.algorithm]}</td>
                <td>{r.waiting.toFixed(2)}</td>
                <td>{r.turnaround.toFixed(2)}</td>
                <td>{r.response.toFixed(2)}</td>
                <td>{percent(r.utilization)}</td>
                <td>{r.throughput.toFixed(3)}</td>
                <td>{r.switches}</td>
                <td>{r.elapsed}</td>
              </tr>
            ))}
          </Table>
          <p className="inset">
            These runs schedule the applied jobs from their arrival times through completion. They exclude
            memory commands and replay history.
          </p>
        </Panel>
      )}
      <Panel title="Recent decisions" icon={Activity}>
        <Decisions />
      </Panel>
    </>
  )
}
