import { ArrowRight, ArrowUpRight, Cable, ChevronRight, SquareTerminal, Terminal, Unplug } from 'lucide-react'
import { Processor } from '../components/Processor'
import { useWorkspace } from '../store/workspace'
import { modules } from './modules'

export function EventLog({ expanded = false }: { expanded?: boolean }) {
  return (
    <section className="log panel">
      <div className="log-heading flex items-center justify-between">
        <h2 className="flex items-center gap-2.5"><SquareTerminal size={19}/>Event log</h2>
        {!expanded && <a className="text-link" href="#events">View log <ArrowRight/></a>}
      </div>
      <div className="empty flex flex-col items-center text-center">
        <Unplug size={24}/>
        <h3>No events yet</h3>
        <p>Events will appear here when the simulation engine is connected.</p>
      </div>
    </section>
  )
}

export function Overview() {
  const openGuide = useWorkspace(state => state.setGuide)
  return (
    <>
      <section className="hero panel">
        <Processor/>
        <div className="hero-copy relative">
          <div className="eyebrow flex items-center gap-2"><Terminal size={16}/> ENGINE STATUS</div>
          <h2>Simulation engine</h2>
          <p>The C++ engine runs locally. WebAssembly integration is planned for a future build.</p>
          <button className="primary" onClick={() => openGuide(true)}>Native setup guide <ArrowRight/></button>
        </div>
      </section>
      <section className="modules">
        <h2>Simulation modules</h2>
        <div className="module-grid grid gap-4">
          {modules.map(({ id, label, icon: Icon, summary }) => (
            <a href={'#' + id} className="module panel" key={id}>
              <div className="flex items-center justify-between">
                <div className="module-icon"><Icon size={21}/></div>
                <ArrowUpRight className="arrow" size={17}/>
              </div>
              <h3>{label}</h3>
              <p>{summary}</p>
            </a>
          ))}
        </div>
      </section>
      <EventLog/>
    </>
  )
}

export function ModulePreview({ id }: { id: string }) {
  const module = modules.find(item => item.id === id)!
  const Icon = module.icon
  return (
    <section className="panel detail">
      <div className="module-icon"><Icon/></div>
      <h2>Planned module</h2>
      <p>{module.detail}</p>
      <p className="flex items-center gap-2"><Cable size={16}/> Browser engine disconnected</p>
      <a className="text-link" href="#overview">Back to overview <ChevronRight/></a>
    </section>
  )
}
