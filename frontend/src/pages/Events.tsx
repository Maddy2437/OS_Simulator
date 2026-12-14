import { useMemo, useState } from 'react'
import { ListTree } from 'lucide-react'
import { Empty, Pager, Panel, Pid, Stats, Table } from '../components/common'
import { act, patch, useCaps, useStateView, useWorkspace } from '../store/workspace'
import type { EventRow } from '../services/types'

export function summary(e: EventRow) {
  if (e.decisions.length) return e.decisions.map((d) => d.reason).join(' ')
  if (e.transitions.length)
    return e.transitions.map((t) => 'P' + t.pid + ' ' + t.from + ' → ' + t.to + ' · ' + t.cause).join(', ')
  if (e.data)
    return Object.entries(e.data)
      .filter(([, v]) => v != null)
      .map(([k, v]) => k + ' ' + (typeof v === 'object' ? JSON.stringify(v) : v))
      .join(' · ')
  return e.space ?? (e.related ? 'Related to P' + e.related : e.outcome)
}
function involves(e: EventRow, id: number) {
  return (
    e.pid === id ||
    e.related === id ||
    e.transitions.some((t) => t.pid === id) ||
    e.slices.some((t) => t.pid === id) ||
    e.decisions.some((d) => d.pid === id || d.other === id) ||
    (e.data && 'victim' in e.data && (e.data.victim.pid === id || e.data.incoming.pid === id))
  )
}
export function Events() {
  const s = useStateView(),
    caps = useCaps(),
    selected = useWorkspace((w) => w.event)
  const [id, setId] = useState(''),
    [type, setType] = useState(''),
    [min, from] = useState(''),
    [max, to] = useState('')
  const [order, sort] = useState('position')
  const [page, jump] = useState(Math.floor(Math.max(selected - 1, 0) / 20))
  const all = useMemo(() => s.events.slice(0, s.position), [s.events, s.position])
  const rows = useMemo(() => {
    const filtered = all.filter(
      (e) =>
        (!id || involves(e, Number(id.replace(/^p/i, '')))) &&
        (!type || type === e.type) &&
        (!min || e.time >= +min) &&
        (!max || e.time <= +max),
    )
    return order === 'position'
      ? filtered
      : filtered.sort((a, b) => (order === 'seq' ? a.sequence - b.sequence : b.sequence - a.sequence))
  }, [all, id, type, min, max, order])
  const count = Math.ceil(rows.length / 20),
    current = Math.min(page, Math.max(0, count - 1))
  const visible = rows.slice(current * 20, current * 20 + 20)
  const row = rows.find((r) => r.position === selected) ?? visible[0]
  return (
    <Panel title={'Event history · ' + rows.length} icon={ListTree}>
      <div
        className="form row"
        onChange={() => {
          jump(0)
          patch({ event: 0 })
        }}
      >
        <label>
          Process ID
          <input placeholder="All PIDs" value={id} onChange={(e) => setId(e.target.value)} />
        </label>
        <label>
          Event type
          <select value={type} onChange={(e) => setType(e.target.value)}>
            <option value="">All events</option>
            {Array.from(new Set([...all.map((e) => e.type), ...(type ? [type] : [])]))
              .sort()
              .map((t) => (
                <option key={t}>{t}</option>
              ))}
          </select>
        </label>
        <label>
          From tick
          <input min={0} type="number" value={min} onChange={(e) => from(e.target.value)} />
        </label>
        <label>
          To tick
          <input min={0} type="number" value={max} onChange={(e) => to(e.target.value)} />
        </label>
        <label>
          Order
          <select value={order} onChange={(e) => sort(e.target.value)}>
            <option value="position">Execution</option>
            <option value="seq">Sequence ↑</option>
            <option value="reverse">Sequence ↓</option>
          </select>
        </label>
      </div>
      {row ? (
        <>
          <div className="selection">
            <div className="row wrap">
              <h2>{row.type}</h2>
              {caps.debugger && (
                <button
                  className="secondary push"
                  onClick={async () => {
                    await act({ op: 'seek', position: row.position })
                    location.hash = 'debugger'
                  }}
                >
                  Open in debugger
                </button>
              )}
            </div>
            <Stats
              items={[
                ['Position', row.position],
                ['Sequence', row.sequence],
                ['Tick', row.time],
                ['Origin', row.origin],
                ['Outcome', row.outcome],
              ]}
            />
            <p>{summary(row)}</p>
            <details>
              <summary>Full event record</summary>
              <pre>{JSON.stringify(row, null, 2)}</pre>
            </details>
          </div>
          <Table headers={['Position', 'Sequence', 'Tick', 'Event', 'PID', 'Details']}>
            {visible.map((e) => (
              <tr
                key={e.position}
                className={row === e ? 'chosen' : ''}
                onClick={() => patch({ event: e.position })}
              >
                <td>{e.position}</td>
                <td>{e.sequence}</td>
                <td>{e.time}</td>
                <td>
                  <button>{e.type}</button>
                </td>
                <td>
                  <Pid id={e.pid} />
                </td>
                <td className="truncate">{summary(e)}</td>
              </tr>
            ))}
          </Table>
          <Pager
            page={current}
            total={count}
            change={(p) => {
              jump(p)
              patch({ event: 0 })
            }}
          />
        </>
      ) : (
        <Empty>{s.position ? 'No events match these filters.' : 'No events recorded yet.'}</Empty>
      )}
    </Panel>
  )
}
