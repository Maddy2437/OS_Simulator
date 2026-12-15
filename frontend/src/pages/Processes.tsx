import { History, Layers3, SquareActivity } from 'lucide-react'
import { Badge, color, Empty, Panel, pid, Pid, Stats, Table } from '../components/common'
import { inspect, useStateView, useWorkspace } from '../store/workspace'

export function ProcessTable({ compact = false }: { compact?: boolean }) {
  const s = useStateView(),
    selected = useWorkspace((w) => w.pid)
  return (
    <Table
      headers={[
        'PID',
        'Name',
        'State',
        ...(compact ? [] : ['Arrival', 'Burst', 'Priority', 'Parent', 'Finish']),
        'Remaining',
      ]}
    >
      {s.processes.map((p) => (
        <tr
          key={p.pid}
          className={!compact && selected === p.pid ? 'chosen' : ''}
          onClick={() => inspect(p.pid)}
        >
          <td>
            <Pid id={p.pid} />
          </td>
          <td>
            <button className="process-name" aria-label={'Inspect P' + p.pid + ' ' + p.name}>
              {p.name}
            </button>
          </td>
          <td>
            <Badge state={p.state} />
          </td>
          {!compact && (
            <>
              <td>{p.arrival}</td>
              <td>{p.burst}</td>
              <td>{p.priority}</td>
              <td>{pid(p.parent)}</td>
              <td>{p.completion ?? '—'}</td>
            </>
          )}
          <td>
            <div className="row">
              <span className="meter">
                <i style={{ width: (p.remaining / p.burst) * 100 + '%', background: color(p.pid) }} />
              </span>
              {p.remaining} / {p.burst}
            </div>
          </td>
        </tr>
      ))}
    </Table>
  )
}
export function Processes() {
  const s = useStateView(),
    selected = useWorkspace((w) => w.pid)
  const p = s.processes.find((p) => p.pid === selected) ?? s.processes[0]
  if (!p) return <Empty>No processes in this scenario.</Empty>
  const space = s.memory.spaces.find((sp) => sp.pid === p.pid)
  const slices = s.segments.filter((seg) => seg.pid === p.pid)
  return (
    <>
      <Panel title="Process table" icon={Layers3}>
        <ProcessTable />
      </Panel>
      <Panel title={'P' + p.pid + ' · ' + p.name} icon={SquareActivity} actions={<Badge state={p.state} />}>
        <Stats
          items={[
            ['Program counter', p.pc],
            ['CPU ticks', p.cpu],
            ['Blocked ticks', p.blocked],
            ['I/O due', p.ioDue],
            [
              'Children',
              s.processes
                .filter((c) => c.parent === p.pid)
                .map((c) => pid(c.pid))
                .join(', ') || '—',
            ],
            [
              'Mapped pages',
              space ? (
                <a key="space" className="link" href="#memory">
                  {space.mapped} of {space.limit / s.memory.pageSize}
                </a>
              ) : (
                'Released'
              ),
            ],
          ]}
        />
      </Panel>
      <div className="split">
        <Panel title="State transitions" icon={History}>
          {p.transitions.length ? (
            <Table headers={['Tick', 'From', 'To', 'Cause']}>
              {p.transitions.map((t, i) => (
                <tr key={i}>
                  <td>{t.at}</td>
                  <td>
                    <Badge state={t.from} />
                  </td>
                  <td>
                    <Badge state={t.to} />
                  </td>
                  <td>{t.cause}</td>
                </tr>
              ))}
            </Table>
          ) : (
            <Empty>Waiting for admission at tick {p.arrival}.</Empty>
          )}
        </Panel>
        <Panel title="CPU execution">
          {slices.length ? (
            <Table headers={['Start', 'End', 'Duration']}>
              {slices.map((seg) => (
                <tr key={seg.start}>
                  <td>{seg.start}</td>
                  <td>{seg.end}</td>
                  <td>{seg.end - seg.start}</td>
                </tr>
              ))}
            </Table>
          ) : (
            <Empty>No execution time recorded.</Empty>
          )}
        </Panel>
      </div>
    </>
  )
}
