import { useInspection } from '../hooks/useInspection'
import { useState } from 'react'
import { BookMarked, GitBranch, History, Split } from 'lucide-react'
import { act, useCaps, useStateView } from '../store/workspace'
import { service } from '../services/simulation'
import { Empty, Panel, pid, Stats, Table } from '../components/common'
import { summary } from './Events'
import type { Checkpoint, Diff } from '../services/types'

function label(c: Checkpoint) {
  return '#' + c.id + ' · ' + c.kind + ' · event ' + c.position + ' · t=' + c.time + ' · B' + c.branch
}
function Compare() {
  const s = useStateView(),
    list = s.checkpoints
  const [a, start] = useState(list[0].id),
    [b, end] = useState(list.at(-1)!.id),
    [result, set] = useState<Diff>()
  const { inspect, invalidate } = useInspection<Diff>(set)
  const options = list.map((c) => (
    <option key={c.id} value={c.id}>
      {label(c)}
    </option>
  ))
  return (
    <Panel title="State comparison" icon={Split}>
      <div className="form row">
        <label>
          Before
          <select
            value={a}
            onChange={(e) => {
              start(+e.target.value)
              invalidate()
              set(undefined)
            }}
          >
            {options}
          </select>
        </label>
        <label>
          After
          <select
            value={b}
            onChange={(e) => {
              end(+e.target.value)
              invalidate()
              set(undefined)
            }}
          >
            {options}
          </select>
        </label>
        <button className="secondary" onClick={() => inspect(service.diff(a, b))}>
          Compare states
        </button>
      </div>
      {result &&
        (result.identical ? (
          <Empty>Identical simulation states.</Empty>
        ) : (
          <Table headers={['Field', 'Before #' + a, 'After #' + b]}>
            {result.rows.map((r) => (
              <tr key={r.label}>
                <td>{r.label}</td>
                {[r.before, r.after].map((v, i) => (
                  <td className="value" key={i}>
                    {v === null
                      ? '—'
                      : typeof v === 'object' && !Array.isArray(v)
                        ? Object.entries(v)
                            .map(([k, x]) => k + ' ' + (x ?? '—'))
                            .join(' · ')
                        : JSON.stringify(v)}
                  </td>
                ))}
              </tr>
            ))}
          </Table>
        ))}
    </Panel>
  )
}
// Each mark occupies its original coordinate. Combine subpaths to avoid one
// React element and DOM node per recorded event. The range still seeks by event.
function ticks(first: number, end: number, total: number) {
  let path = ''
  for (let i = first; i <= end; i++) path += 'M' + (i * 1000) / total + ' 10v14'
  return path
}
export function Debugger() {
  const s = useStateView(),
    caps = useCaps()
  const [position, setPosition] = useState(''),
    [time, setTime] = useState(''),
    [burst, edit] = useState('3')
  const total = s.events.length,
    branch = s.branches.find((b) => b.id === s.branch)!
  const checkpoints = s.checkpoints.filter((c) => c.branch === s.branch)
  const seek = (position: number) => act({ op: 'seek', position })
  const last = s.events[s.position - 1]
  const valid = (v: string, max: number) => /^\d+$/.test(v) && +v <= max
  return (
    <>
      <Panel
        title="Execution timeline"
        icon={History}
        actions={
          <button className="primary" onClick={() => act({ op: 'checkpoint' })}>
            <BookMarked />
            Create checkpoint
          </button>
        }
      >
        <div className="inset">
          <div className="row wrap">
            <b>
              Event {s.position} / {total}
            </b>
            <span>Tick {s.time}</span>
            <span className="mint push">
              {s.position < total ? 'Historical state' : !s.pending ? 'Completed' : 'Live boundary'} ·{' '}
              {branch.name}
            </span>
          </div>
          <div className="rail">
            <svg
              viewBox="0 0 1000 28"
              preserveAspectRatio="none"
              aria-label="Executed events and checkpoints"
              role="img"
            >
              <path d={ticks(1, s.position, total)} stroke="#43e4aa" />
              <path d={ticks(s.position + 1, total, total)} stroke="#67737b" />
              {checkpoints.map((c) => (
                <path
                  key={c.id}
                  d={'M' + (c.position * 1000) / (total || 1) + ' 1l5 5 -5 5 -5 -5Z'}
                  fill="#ffbc70"
                />
              ))}
            </svg>
            <input
              type="range"
              aria-label="Execution cursor"
              min="0"
              max={total}
              value={s.position}
              onChange={(e) => seek(Number(e.target.value))}
            />
          </div>
          <div className="row wrap">
            <button className="link" onClick={() => seek(0)}>
              Beginning
            </button>
            <small>◆ Checkpoint</small>
            <button className="link push" onClick={() => seek(total)}>
              Latest recorded
            </button>
          </div>
        </div>
        {last ? (
          <p className="inset">
            <b>{last.type}</b> · {summary(last)}
          </p>
        ) : (
          <Empty>Initial checkpoint. No events executed.</Empty>
        )}
        <Stats
          items={[
            ['Running', pid(s.running)],
            ['Ready', s.ready.map(pid).join(', ') || '—'],
            ['Occupied frames', s.memory.occupied],
            ['Faults', s.memory.faults],
            ['Write-backs', s.memory.writes],
            ['Pending', s.pending],
          ]}
        />
        <div className="form row">
          <label>
            Event position
            <input
              type="number"
              min={0}
              max={total}
              value={position}
              onChange={(e) => setPosition(e.target.value)}
            />
          </label>
          <button className="secondary" disabled={!valid(position, total)} onClick={() => seek(+position)}>
            Seek event
          </button>
          <label>
            Timestamp
            <input type="number" min={0} value={time} onChange={(e) => setTime(e.target.value)} />
          </label>
          <button
            className="secondary"
            disabled={!valid(time, 1000000)}
            onClick={() => act({ op: 'time', time: +time })}
          >
            Seek tick
          </button>
          <p>Includes every recorded event through this tick.</p>
        </div>
      </Panel>
      <div className="split">
        <Panel title="Checkpoints" icon={BookMarked}>
          <div className="scroll">
            {checkpoints
              .slice()
              .reverse()
              .map((c) => (
                <div key={c.id} className="event row">
                  <span>{label(c)}</span>
                  <button
                    className="link push"
                    aria-label={'Restore checkpoint ' + c.id}
                    onClick={() => act({ op: 'restore', id: c.id })}
                  >
                    Restore
                  </button>
                </div>
              ))}
          </div>
        </Panel>
        {caps.branches && (
          <Panel title="Branches" icon={GitBranch}>
            <div className="form row">
              <label>
                Active branch
                <select value={s.branch} onChange={(e) => act({ op: 'select', id: +e.target.value })}>
                  {s.branches.map((b) => (
                    <option key={b.id} value={b.id}>
                      {b.id} · {b.name}
                    </option>
                  ))}
                </select>
              </label>
              {branch.parent && (
                <p>
                  From B{branch.parent} at event {branch.fork}
                </p>
              )}
            </div>
            <p className="inset">
              Fork here to add a job. Switching branches returns to the selected branch’s last recorded event.
            </p>
            <div className="form row">
              <label>
                Job burst
                <input type="number" min={1} max={100} value={burst} onChange={(e) => edit(e.target.value)} />
              </label>
              <button
                className="secondary"
                disabled={!valid(burst, 100) || +burst < 1}
                onClick={() => act({ op: 'fork', name: 'experiment-' + s.branches.length, burst: +burst })}
              >
                Fork with job
              </button>
            </div>
          </Panel>
        )}
      </div>
      <Compare key={s.checkpoints.length} />
    </>
  )
}
