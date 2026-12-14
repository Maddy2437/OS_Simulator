import { useState } from 'react'
import { Database, HardDrive, ScanLine, TableProperties } from 'lucide-react'
import { color, Empty, Panel, percent, pid, Pid, Stats, Table } from '../components/common'
import { service } from '../services/simulation'
import { message, patch, useStateView, useWorkspace } from '../store/workspace'
import type { Access, PagingResult, Reference } from '../services/types'

export function Frames({ compact = false }: { compact?: boolean }) {
  const m = useStateView().memory
  const [hover, set] = useState<number>()
  const frames = new Map(m.frames.map((p) => [p.frame, p]))
  function describe(n: number) {
    const f = frames.get(n)
    return (
      'Frame ' +
      n +
      ' · ' +
      (f
        ? pid(f.pid) +
          ' · VPN ' +
          f.vpn +
          ' · ' +
          (f.dirty ? 'dirty' : 'clean') +
          ' · ' +
          (f.accessed ? 'accessed' : 'untouched')
        : 'Free')
    )
  }
  return (
    <div className="map">
      <div
        className="frames"
        style={{ gridTemplateColumns: 'repeat(' + Math.min(m.total, 8) + ',minmax(0,1fr))' }}
      >
        {Array.from({ length: m.total }, (_, n) => {
          const f = frames.get(n)
          const hue = f && color(f.pid)
          return (
            <button
              key={n}
              className={f ? 'occupied' : ''}
              title={describe(n)}
              aria-label={describe(n)}
              style={hue ? { color: hue, backgroundColor: hue + '22', borderColor: hue + '70' } : {}}
              onFocus={() => set(n)}
              onMouseEnter={() => set(n)}
              onBlur={() => set(undefined)}
              onMouseLeave={() => set(undefined)}
              onClick={() => {
                set(n)
                if (f) {
                  patch({ pid: f.pid })
                  if (compact) location.hash = 'memory'
                }
              }}
            >
              {compact ? (
                f ? (
                  pid(f.pid)
                ) : (
                  '–'
                )
              ) : (
                <>
                  {n}
                  <br />
                  {f ? pid(f.pid) + ' · ' + f.vpn : 'Free'}
                  <br />
                  {f ? (f.dirty ? 'D' : '–') + ' ' + (f.accessed ? 'A' : '–') : '–'}
                </>
              )}
            </button>
          )
        })}
      </div>
      <div className="row mapkey">
        {hover !== undefined ? (
          describe(hover)
        ) : (
          <>
            <span>{m.occupied} allocated</span>
            <span>{m.free} free</span>
            <span className="push">{m.pageSize} B / frame</span>
          </>
        )}
      </div>
      {!compact && (
        <p>
          Each cell shows the frame number, process and VPN. D marks dirty pages and A marks accessed pages.
          Select an occupied frame to inspect its owner.
        </p>
      )}
    </div>
  )
}

function Probe({ process }: { process: number }) {
  const [address, setAddress] = useState('42'),
    [access, setAccess] = useState<Access>('Read')
  const [result, set] = useState<Reference>()
  const valid = /^\d+$/.test(address) && Number(address) <= 1000000
  const fixed = useStateView().memory.policy === 'Optimal'
  return (
    <Panel title="Address translation" icon={ScanLine}>
      {fixed ? (
        <Empty>Optimal uses a fixed trace. Choose FIFO or LRU to probe another address.</Empty>
      ) : (
        <>
          <form
            className="row form"
            onSubmit={(e) => {
              e.preventDefault()
              if (valid)
                service
                  .probe({ pid: process, address: Number(address), access })
                  .then(set)
                  .catch((e) => patch({ error: message(e) }))
            }}
          >
            <label>
              Virtual byte address
              <input
                aria-label="Virtual byte address"
                inputMode="numeric"
                value={address}
                onChange={(e) => {
                  set(undefined)
                  setAddress(e.target.value)
                }}
              />
            </label>
            <label>
              Operation
              <select
                value={access}
                onChange={(e) => {
                  set(undefined)
                  setAccess(e.target.value as Access)
                }}
              >
                {['Read', 'Write', 'Execute'].map((x) => (
                  <option key={x}>{x}</option>
                ))}
              </select>
            </label>
            <button className="primary" disabled={!valid}>
              Translate
            </button>
          </form>
          {!valid && (
            <p className="alert" role="alert">
              Enter an integer between 0 and 1,000,000.
            </p>
          )}
          {result && (
            <div aria-live="polite">
              <Stats
                items={[
                  ['VPN', result.vpn],
                  ['Offset', result.offset],
                  ['TLB', result.tlb],
                  ['PFN', result.frame],
                  ['Physical address', result.physical],
                ]}
              />
              <p className="inset mono">
                {result.tlb === 'Miss' ? 'Page table · ' : result.tlb === 'Hit' ? 'Cached · ' : ''}
                {result.initial === 'NotPresent' ? 'Page fault → ' + result.resolution + ' → ' : ''}
                {result.status}
                {result.replacement &&
                  ' · evicted ' +
                    pid(result.replacement.victim.pid) +
                    ' VPN ' +
                    result.replacement.victim.vpn +
                    (result.replacement.dirty ? ' · write-back' : '')}
              </p>
            </div>
          )}
          <p className="inset">
            Probes use a copy of {pid(process)} at this event. They leave the timeline, TLB and counters
            unchanged.
          </p>
        </>
      )}
    </Panel>
  )
}

function References({ rows }: { rows: Reference[] }) {
  return rows.length ? (
    <Table
      headers={[
        'Tick',
        'PID',
        'Access',
        'VA',
        'VPN',
        'TLB',
        'First check',
        'Resolution',
        'PFN',
        'PA',
        'Victim',
        'Write-back',
      ]}
    >
      {rows.map((r, i) => (
        <tr key={i}>
          <td>{r.at}</td>
          <td>
            <Pid id={r.pid} />
          </td>
          <td>{r.access}</td>
          <td>{r.address}</td>
          <td>{r.vpn}</td>
          <td>{r.tlb}</td>
          <td>{r.initial === 'NotPresent' ? 'Page fault' : r.initial}</td>
          <td>{r.resolution}</td>
          <td>{r.frame ?? '—'}</td>
          <td>{r.physical ?? '—'}</td>
          <td>
            {r.replacement ? pid(r.replacement.victim.pid) + ' · VPN ' + r.replacement.victim.vpn : '—'}
          </td>
          <td>{r.replacement?.dirty ? 'Yes' : '—'}</td>
        </tr>
      ))}
    </Table>
  ) : (
    <Empty>This scenario has no executed memory requests yet.</Empty>
  )
}
export function MemoryExplorer() {
  const s = useStateView(),
    m = s.memory,
    selected = useWorkspace((w) => w.pid)
  const space = m.spaces.find((x) => x.pid === selected) ?? m.spaces[0]
  const [runs, set] = useState<PagingResult[]>([]),
    [index, pick] = useState(0)
  const invalidations = s.events
    .slice(0, s.position)
    .filter((e) => e.type === 'TlbInvalidated' || e.type === 'TlbEntryEvicted')
  return (
    <>
      <div className="split">
        <Panel
          title="Physical frames"
          icon={HardDrive}
          actions={
            <b>
              {m.policy} · {percent(m.utilization)}
            </b>
          }
        >
          <Frames />
        </Panel>
        <Panel
          title="Translation cache"
          icon={Database}
          actions={
            <b>
              LRU · {m.tlb.length} / {m.capacity}
            </b>
          }
        >
          <Stats
            items={[
              ['Hits', m.hits],
              ['Misses', m.misses],
              ['Invalidations', m.invalidations],
              ['Evictions', m.tlbEvictions],
            ]}
          />
          {m.tlb.length ? (
            <Table headers={['PID', 'VPN', 'PFN', 'Access', 'Last use']}>
              {m.tlb.map((t) => (
                <tr key={t.frame}>
                  <td>
                    <Pid id={t.pid} />
                  </td>
                  <td>{t.vpn}</td>
                  <td>{t.frame}</td>
                  <td>{t.permissions}</td>
                  <td>{t.lastUse}</td>
                </tr>
              ))}
            </Table>
          ) : (
            <Empty>No cached translations.</Empty>
          )}
          {invalidations.length > 0 && (
            <details className="inset">
              <summary>Cache removals ({invalidations.length})</summary>
              {invalidations.map((e) => (
                <a
                  className="event row"
                  href="#events"
                  key={e.position}
                  onClick={() => patch({ event: e.position })}
                >
                  t={e.time} · {pid(e.pid)} · {e.type} {e.data && 'vpn' in e.data && 'VPN ' + e.data.vpn}
                </a>
              ))}
            </details>
          )}
        </Panel>
      </div>
      {space ? (
        <>
          <label className="row wrap">
            Address space
            <select value={space.pid} onChange={(e) => patch({ pid: Number(e.target.value) })}>
              {m.spaces.map((sp) => (
                <option key={sp.pid} value={sp.pid}>
                  P{sp.pid} · {s.processes.find((p) => p.pid === sp.pid)?.name}
                </option>
              ))}
            </select>
            {space.limit} bytes
          </label>
          <div className="split">
            <Panel title="Page table" icon={TableProperties}>
              {space.pages.length ? (
                <Table headers={['VPN', 'PFN', 'Present', 'R W X', 'Dirty', 'Accessed']}>
                  {space.pages.map((p) => (
                    <tr className={p.present ? '' : 'absent'} key={p.vpn}>
                      <td>{p.vpn}</td>
                      <td>{p.frame ?? '—'}</td>
                      <td>{p.present ? '1' : '0 · absent'}</td>
                      <td>{p.permissions.split('').join(' ')}</td>
                      <td>{+p.dirty}</td>
                      <td>{+p.accessed}</td>
                    </tr>
                  ))}
                </Table>
              ) : (
                <Empty>No pages reserved for this process.</Empty>
              )}
            </Panel>
            <Probe key={space.pid + '-' + s.position} process={space.pid} />
          </div>
        </>
      ) : (
        <Empty>All address spaces have been released. Step backward to inspect a live mapping.</Empty>
      )}
      <Panel
        title="Page references"
        actions={
          <button
            className="secondary"
            onClick={() =>
              service
                .belady()
                .then(set)
                .catch((e) => patch({ error: message(e) }))
            }
          >
            Compare Belady trace
          </button>
        }
      >
        <Stats
          items={[
            ['Demand faults', m.faults],
            ['All faults', m.allFaults],
            ['Fault rate', percent(m.faultRate * 100)],
            ['Evictions', m.evictions],
            ['Write-backs', m.writes],
          ]}
        />
        <References rows={m.references} />
      </Panel>
      {runs.length > 0 && (
        <Panel title="Belady’s anomaly · independent reference runs">
          <div className="row wrap inset">
            {runs.map((r, i) => (
              <button key={i} className={index === i ? 'primary' : 'secondary'} onClick={() => pick(i)}>
                {r.policy} · {r.frames} frames · {r.faults} faults
              </button>
            ))}
          </div>
          <p className="inset">
            FIFO keeps load order even on hits. With four frames, step 7 removes page 1 just before its next
            use. Optimal uses the predefined future.
          </p>
          <References rows={runs[index].references} />
        </Panel>
      )}
    </>
  )
}
