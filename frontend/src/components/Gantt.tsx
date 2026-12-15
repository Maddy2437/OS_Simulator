import { useState } from 'react'
import { ChartNoAxesGantt, Minus, Plus } from 'lucide-react'
import { useConfig, useStateView } from '../store/workspace'
import { algorithms, type Segment } from '../services/types'
import { color, Empty, Link, Panel, pid } from './common'

export function describe(s: Segment, dispatched?: number | null) {
  const redirected = dispatched && dispatched !== s.reserved
  const label = s.pid
    ? pid(s.pid)
    : s.kind === 'Idle'
      ? 'Idle'
      : 'Switch ' +
        pid(s.from) +
        ' → ' +
        (redirected ? pid(dispatched) + ' (reserved ' + pid(s.reserved) + ')' : pid(s.reserved))
  return label + ' · [' + s.start + ', ' + s.end + ') · ' + (s.end - s.start) + ' ticks'
}

export function Gantt({ compact = false }: { compact?: boolean }) {
  const { segments, time, processes, running } = useStateView()
  const config = useConfig()
  const [zoom, setZoom] = useState(1)
  const [selected, select] = useState<number>()
  // A switch records the initial reservation. A better arrival can win before dispatch.
  const detail = (i: number) => describe(segments[i], i + 1 < segments.length ? segments[i + 1].pid : running)
  const interval = Math.max(1, Math.ceil(time / Math.max(12, segments.length * 1.2)))
  const labels = Array.from({ length: Math.ceil(time / interval) }, (_, i) => i * interval)
  if (labels.length > 1 && time - labels.at(-1)! < interval * 0.65) labels.pop()
  return (
    <Panel
      title="CPU timeline"
      icon={ChartNoAxesGantt}
      extra="timeline"
      actions={
        <>
          <span className="mono algorithm">
            {algorithms[config.algorithm]}
            {config.algorithm === 'rr' ? ' · q=' + config.quantum : ''}
          </span>
          <div className="zoom row">
            <button aria-label="Zoom out" disabled={zoom === 1} onClick={() => setZoom(zoom / 2)}>
              <Minus />
            </button>
            <button aria-label="Zoom in" disabled={zoom === 8} onClick={() => setZoom(zoom * 2)}>
              <Plus />
            </button>
          </div>
          {compact && <Link to="scheduling">Open lab</Link>}
        </>
      }
    >
      {time ? (
        <>
          <div className="scroll graph">
            <div
              style={{
                width: zoom * 100 + '%',
                minWidth:
                  Math.max(500, segments.length * 38, Math.min(time * 26, segments.length * 150)) * zoom,
              }}
            >
              <div className="track">
                {segments.map((s, i) => (
                  <button
                    key={s.start}
                    title={detail(i)}
                    aria-label={detail(i)}
                    className={'segment ' + s.kind}
                    style={{
                      width: (100 * (s.end - s.start)) / time + '%',
                      backgroundColor: s.pid ? color(s.pid) : undefined,
                    }}
                    onMouseEnter={() => select(i)}
                    onMouseLeave={() => select(undefined)}
                    onFocus={() => select(i)}
                    onBlur={() => select(undefined)}
                    onClick={() => select(i)}
                  >
                    {s.pid ? pid(s.pid) : s.kind === 'Idle' ? 'Idle' : ''}
                  </button>
                ))}
              </div>
              <div className="axis">
                {labels.map((t) => (
                  <span key={t} style={{ left: (100 * t) / time + '%' }}>
                    {t}
                  </span>
                ))}
                <span style={{ left: '100%' }}>{time}</span>
              </div>
            </div>
          </div>
          <div className="legend row">
            {selected !== undefined && segments[selected] ? (
              <strong>{detail(selected)}</strong>
            ) : (
              <>
                {processes
                  .filter((p) => segments.some((s) => s.pid === p.pid))
                  .map((p) => (
                    <span key={p.pid}>
                      <i style={{ background: color(p.pid) }} />
                      {pid(p.pid)}
                    </span>
                  ))}
                {segments.some((s) => s.kind === 'Switch') && (
                  <span>
                    <i className="Switch" />
                    Context switch
                  </span>
                )}
                {segments.some((s) => s.kind === 'Idle') && (
                  <span>
                    <i className="Idle" />
                    Idle
                  </span>
                )}
                <small className="push">Time (ticks)</small>
              </>
            )}
          </div>
        </>
      ) : (
        <Empty>Advance the simulation to record CPU time.</Empty>
      )}
    </Panel>
  )
}
