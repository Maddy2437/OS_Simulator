import { memo, useEffect, useRef, useState } from 'react'
import {
  ArrowUpRight,
  BookOpen,
  Box,
  Bug,
  ChevronDown,
  CircleHelp,
  GitBranch,
  Menu,
  PanelLeft,
  Pause,
  Play,
  RotateCcw,
  SkipBack,
  SkipForward,
  SlidersHorizontal,
  Timer,
  X,
  ChevronsRight,
  ListOrdered,
  Binary,
} from 'lucide-react'
import { pages, repository, type Page } from './pages/modules'
import { scenarios } from './pages/scenarios'
import { Overview } from './pages/Overview'
import { Processes } from './pages/Processes'
import { Scheduling } from './pages/Scheduling'
import { MemoryExplorer } from './pages/Memory'
import { Events } from './pages/Events'
import { Debugger } from './pages/Debugger'
import { Guide } from './components/Guide'
import {
  act,
  initialize,
  load,
  patch,
  pause,
  play,
  useCaps,
  useConfig,
  useStateView,
  useWorkspace,
} from './store/workspace'
import mark from './mark.svg'

const views = {
  overview: Overview,
  processes: Processes,
  scheduling: Scheduling,
  memory: MemoryExplorer,
  events: Events,
  debugger: Debugger,
}
const current = () => pages.find((p) => p.id === location.hash.slice(1)) ?? pages[0]

const Navigation = memo(function Navigation({ page, close }: { page: Page; close?: () => void }) {
  const phase = useWorkspace((s) => s.phase)
  return (
    <>
      <div className="brand row">
        <a className="row" href="#overview" onClick={close}>
          <img src={mark} alt="" width="31" />
          KERNEL<span>X</span>
        </a>
        {close && (
          <button className="icon push" onClick={close} aria-label="Close navigation">
            <X />
          </button>
        )}
      </div>
      <nav aria-label="Workspace">
        {['Workspace', 'Inspection'].map((section, i) => (
          <div key={section}>
            <h2>{section}</h2>
            {pages.slice(i ? 4 : 0, i ? 6 : 4).map(({ id, icon: Icon, label }) => (
              <a
                key={id}
                href={'#' + id}
                title={label}
                onClick={close}
                aria-current={page === id ? 'page' : undefined}
              >
                <Icon />
                <span>{label}</span>
              </a>
            ))}
          </div>
        ))}
      </nav>
      <div className="foot">
        <button
          title="Quick guide"
          onClick={() => {
            close?.()
            patch({ guide: true })
          }}
        >
          <CircleHelp />
          <span>Quick guide</span>
        </button>
        <a
          href={repository + '/blob/main/docs/USER_GUIDE.md'}
          title="Documentation"
          target="_blank"
          rel="noreferrer"
        >
          <BookOpen />
          <span>Documentation</span>
          <ArrowUpRight className="push" />
        </a>
        <a href={repository} title="GitHub repository" target="_blank" rel="noreferrer">
          <GitBranch />
          <span>GitHub</span>
          <ArrowUpRight className="push" />
        </a>
        <div className={'connection ' + phase} title={phase === 'ready' ? 'Engine online' : phase}>
          <Binary />
          <div>
            <strong>
              <i />
              {phase === 'ready' ? 'Engine online' : phase === 'offline' ? 'Engine offline' : 'Connecting'}
            </strong>
            <small>C++20 · WebAssembly</small>
          </div>
        </div>
      </div>
    </>
  )
})

function Controls({ open }: { open: () => void }) {
  const { speed, collapsed, playing, busy, state: s, config, caps } = useWorkspace()
  const branch = s?.branches.find((b) => b.id === s.branch)
  const checkpoint = s?.checkpoints.reduce<(typeof s.checkpoints)[number] | undefined>(
    (last, c) =>
      c.branch === s.branch && c.position <= s.position && (!last || last.position <= c.position) ? c : last,
    undefined,
  )
  return (
    <header className="row">
      <button
        className="icon desktop"
        aria-label="Toggle sidebar"
        aria-expanded={!collapsed}
        onClick={() => patch({ collapsed: !collapsed })}
      >
        <PanelLeft />
      </button>
      <button className="icon mobile" aria-label="Open navigation" onClick={open}>
        <Menu />
      </button>
      <div className="divider desktop" />
      <div className="row transport">
        <button
          className="primary"
          disabled={!s?.pending || busy}
          onClick={() => (playing ? pause() : play())}
        >
          {playing ? <Pause fill="currentColor" /> : <Play fill="currentColor" />}
          {playing ? 'Pause' : 'Play'}
        </button>
        {caps?.debugger && (
          <button
            className="icon"
            title="Step backward"
            aria-label="Step backward"
            disabled={!s?.position || busy || playing}
            onClick={() => act({ op: 'back' })}
          >
            <SkipBack />
          </button>
        )}
        <button
          className="icon"
          title="Step forward"
          aria-label="Step forward"
          disabled={!s?.pending || busy || playing}
          onClick={() => act({ op: 'advance', steps: 1 })}
        >
          <SkipForward />
        </button>
        <button
          className="icon"
          title="Run to completion"
          aria-label="Run to completion"
          disabled={!s?.pending || busy || playing}
          onClick={() => play(true)}
        >
          <ChevronsRight />
        </button>
        <button
          className="icon"
          title="Reset"
          aria-label="Reset"
          disabled={!config || !s}
          onClick={() => config && load(config)}
        >
          <RotateCcw />
        </button>
        <select
          aria-label="Simulation speed"
          value={speed}
          onChange={(e) => patch({ speed: Number(e.target.value) })}
        >
          {[0.5, 1, 2, 4, 10].map((x) => (
            <option key={x} value={x}>
              {x}×
            </option>
          ))}
        </select>
      </div>
      <div className="divider desktop" />
      <div className="row readouts">
        <div>
          <Timer />
          <span>Time</span> <b data-testid="time">{s?.time ?? '—'}</b> ticks
        </div>
        <div>
          <ListOrdered />
          <span>Events</span> <b data-testid="cursor">{s?.position ?? '—'}</b>
        </div>
      </div>
      {caps?.debugger && branch && (
        <a className="branch row push" title="Open debugger" href="#debugger">
          <GitBranch />
          {branch.name}
          {checkpoint && <small> · CP {checkpoint.id}</small>}
          <ChevronDown />
        </a>
      )}
    </header>
  )
}

function View({ id, title }: { id: Page; title: string }) {
  const s = useStateView(),
    config = useConfig(),
    caps = useCaps()
  const playing = useWorkspace((w) => w.playing)
  const status = playing ? 'Playing' : s.position < s.events.length ? 'Historical' : s.status
  const Content = views[id]
  return (
    <>
      <div className="title row">
        <h1>{title}</h1>
        <span className={'badge ' + status}>
          <i />
          {status}
        </span>
        <div className="row push chooser">
          <label className="scenario row">
            <Box />
            <select
              aria-label="Scenario"
              value={config.name}
              onChange={(e) => {
                const next = scenarios.find((x) => x.name === e.target.value)
                if (next) void load(next)
              }}
            >
              {!scenarios.includes(config) && <option>{config.name}</option>}
              {scenarios.map((x) => (
                <option key={x.name}>{x.name}</option>
              ))}
            </select>
            <ChevronDown />
          </label>
          <a
            className="secondary"
            href="#scheduling"
            onClick={() => {
              if (id === 'scheduling') document.getElementById('configuration')?.scrollIntoView()
            }}
            title="Configure workload"
            aria-label="Configure workload"
          >
            <SlidersHorizontal />
          </a>
        </div>
      </div>
      {id === 'overview' || caps[id] ? (
        <Content />
      ) : (
        <section className="panel empty">
          <Bug />
          This engine does not support {title}.
        </section>
      )}
    </>
  )
}

export function App() {
  const [page, setPage] = useState(current)
  const collapsed = useWorkspace((w) => w.collapsed)
  const session = useWorkspace((w) => w.session)
  const phase = useWorkspace((w) => w.phase)
  const branch = useWorkspace((w) => w.state?.branch)
  const error = useWorkspace((w) => w.error)
  const drawer = useRef<HTMLDialogElement>(null)
  const main = useRef<HTMLElement>(null)
  useEffect(() => {
    void initialize()
    const change = () => {
      setPage(current())
      if (drawer.current?.open) drawer.current.close()
      window.scrollTo(0, 0)
      main.current?.focus({ preventScroll: true })
    }
    window.addEventListener('hashchange', change)
    return () => window.removeEventListener('hashchange', change)
  }, [])
  useEffect(() => {
    document.title = page.label + ' · KERNELX'
  }, [page])
  return (
    <div className={'shell' + (collapsed ? ' compact' : '')}>
      <button className="skip" onClick={() => main.current?.focus()}>
        Skip to simulation
      </button>
      <aside>
        <Navigation page={page.id} />
      </aside>
      <dialog className="drawer" aria-label="Navigation" ref={drawer}>
        <Navigation page={page.id} close={() => drawer.current?.close()} />
      </dialog>
      <div className="workspace">
        <Controls open={() => drawer.current?.showModal()} />
        {error && (
          <div className="alert row" role="alert">
            {error}
            {phase === 'offline' ? (
              <button className="secondary" onClick={() => location.reload()}>
                Reconnect
              </button>
            ) : (
              <button
                className="icon push"
                aria-label="Dismiss error"
                onClick={() => patch({ error: undefined })}
              >
                <X />
              </button>
            )}
          </div>
        )}
        <main aria-label="Simulation" ref={main} tabIndex={-1}>
          {branch ? (
            <View id={page.id} title={page.title} key={session + '-' + branch} />
          ) : (
            <div className="panel empty" role="status">
              {phase === 'offline'
                ? 'Engine unavailable. Check the WebAssembly build and reload.'
                : 'Loading simulation…'}
            </div>
          )}
        </main>
      </div>
      <Guide />
    </div>
  )
}
