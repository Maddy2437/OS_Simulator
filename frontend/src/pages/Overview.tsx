import { Activity, Cpu, Database, HardDrive, Layers3, ListTree, MemoryStick, Zap } from 'lucide-react'
import { patch, useCaps, useStateView } from '../store/workspace'
import { Empty, Link, Panel, percent, pid, Pid } from '../components/common'
import { Gantt } from '../components/Gantt'
import { ProcessTable } from './Processes'
import { Frames } from './Memory'

function Gauge({ value }: { value: number }) {
  return (
    <svg className="gauge" viewBox="0 0 44 44" aria-hidden="true">
      <circle cx="22" cy="22" r="18" stroke="#2c3238" />
      <circle
        cx="22"
        cy="22"
        r="18"
        stroke="currentColor"
        pathLength="100"
        strokeDasharray={value + ' 100'}
        strokeLinecap="round"
      />
    </svg>
  )
}
export function Overview() {
  const s = useStateView(),
    caps = useCaps()
  const m = s.memory
  const distribution = ['New', 'Ready', 'Running', 'Blocked', 'Terminated']
    .map((state) => state + ' ' + s.processes.filter((p) => p.state === state).length)
    .join(' · ')
  const blocked = s.processes.filter((p) => p.state === 'Blocked').length
  const recent = s.events.slice(Math.max(0, s.position - 5), s.position).reverse()
  const cards = [
    {
      show: caps.scheduling,
      title: 'CPU utilization',
      icon: Cpu,
      value: percent(s.metrics.utilization),
      gauge: s.metrics.utilization,
      info: s.running ? 'Running ' + pid(s.running) : s.target ? 'Switch to ' + pid(s.target) : 'CPU idle',
    },
    {
      show: caps.memory,
      title: 'Physical memory',
      icon: MemoryStick,
      value: percent(m.utilization),
      gauge: m.utilization,
      info: m.occupied + ' / ' + m.total + ' frames',
    },
    {
      show: caps.processes,
      title: 'Processes',
      icon: Layers3,
      value: s.processes.length,
      info: s.ready.length + ' ready  ·  ' + blocked + ' blocked',
    },
    {
      show: caps.memory,
      title: 'Page faults',
      icon: Zap,
      value: m.faults,
      info: m.evictions + ' evictions  ·  ' + m.writes + ' write-backs',
    },
  ]
  return (
    <>
      <div className="cards">
        {cards
          .filter((x) => x.show)
          .map(({ title, icon: Icon, value, info, gauge }) => (
            <section key={title} className="panel metric">
              <h2>
                <Icon />
                {title}
              </h2>
              <strong>{value}</strong>
              <p>{info}</p>
              {gauge !== undefined && <Gauge value={gauge} />}
              {title === 'Processes' && (
                <div
                  className="distribution"
                  tabIndex={0}
                  title={distribution}
                  aria-label={distribution}
                  role="img"
                >
                  {s.processes.map((p) => (
                    <i key={p.pid} className={p.state} />
                  ))}
                </div>
              )}
            </section>
          ))}
      </div>
      {caps.scheduling && <Gantt compact />}
      <div className="split">
        {caps.processes && (
          <Panel title="Processes" icon={Layers3} actions={<Link to="processes">Explore</Link>}>
            <ProcessTable compact />
          </Panel>
        )}
        {caps.memory && (
          <Panel title="Memory map" icon={HardDrive} actions={<Link to="memory">Inspect</Link>}>
            <Frames compact />
            <div className="footline row">
              <span className="row">
                <Database /> TLB hit rate
              </span>
              <b>{m.hits + m.misses ? percent(m.hitRatio * 100) : '—'}</b>
              <small className="push">
                {m.hits} hits · {m.misses} misses
              </small>
            </div>
          </Panel>
        )}
      </div>
      <div className="split">
        {caps.events && (
          <Panel title="Recent events" icon={ListTree} actions={<Link to="events">View all</Link>}>
            {recent.length ? (
              recent.map((e) => (
                <a
                  key={e.position}
                  className="event row"
                  href="#events"
                  onClick={() => patch({ event: e.position })}
                >
                  <small>#{e.sequence}</small>
                  <b>{e.type}</b>
                  <Pid id={e.pid} />
                  <small className="push">t = {e.time}</small>
                </a>
              ))
            ) : (
              <Empty>No events recorded yet.</Empty>
            )}
          </Panel>
        )}
        {caps.scheduling && (
          <Panel title="Scheduler decisions" icon={Activity} actions={<Link to="debugger">Debug</Link>}>
            <Decisions limit={3} />
          </Panel>
        )}
      </div>
    </>
  )
}
export function Decisions({ limit = 50 }: { limit?: number }) {
  const s = useStateView()
  const choices = s.events
    .slice(0, s.position)
    .flatMap((e) => e.decisions.map((d) => ({ ...d, time: e.time })))
    .slice(-limit)
    .reverse()
  return choices.length ? (
    <div className="decisions">
      {choices.map((d, i) => (
        <div key={i} className="row">
          <small>t = {d.time}</small>
          <p>{d.reason}</p>
        </div>
      ))}
    </div>
  ) : (
    <Empty>No scheduler decisions yet.</Empty>
  )
}
