import { useEffect, useRef, useState } from 'react'
import { ArrowUpRight, BookOpen, ChevronRight, CircleHelp, Menu, PanelLeft, X } from 'lucide-react'
import { pages, repository } from './pages/modules'
import { Overview, EventLog, ModulePreview } from './pages/Overview'
import { Guide } from './components/Guide'
import { useWorkspace } from './store/workspace'
import mark from './mark.svg'

function Navigation({ close }: { close?: () => void }) {
  const setGuide = useWorkspace(state => state.setGuide)
  return (
    <>
      <div className="brand flex items-center">
        <a href="#overview" onClick={close} className="flex items-center gap-2.5" aria-label="KERNELX home">
          <img src={mark} alt="" width="32"/><span>KERNEL<span className="mint">X</span></span>
        </a>
        {close && <button className="icon-button ml-auto" onClick={close} aria-label="Close navigation"><X size={19}/></button>}
      </div>
      <nav aria-label="Workspace">
        <div className="nav-label">WORKSPACE</div>
        {pages.map(({ id, label, icon: Icon }) => (
          <a href={'#' + id} title={label} onClick={close} key={id} aria-current={currentPage().id === id ? 'page' : undefined}>
            <Icon/><span>{label}</span>
          </a>
        ))}
      </nav>
      <div className="nav-bottom mt-auto">
        <a href={repository + '#readme'} target="_blank" rel="noreferrer" title="Documentation">
          <BookOpen/><span>Documentation</span><ArrowUpRight className="ml-auto external"/>
        </a>
        <button title="Setup guide" onClick={() => {close?.(); setGuide(true)}}><CircleHelp/><span>Setup guide</span></button>
        <div className="version"><span>KernelX</span> v0.1.0</div>
      </div>
    </>
  )
}

const currentPage = () => pages.find(page => page.id === location.hash.slice(1)) ?? pages[0]

export function App() {
  const [page, setPage] = useState(currentPage)
  const { collapsed, toggleSidebar } = useWorkspace()
  const drawer = useRef<HTMLDialogElement>(null)
  const main = useRef<HTMLElement>(null)
  useEffect(() => {
    const change = () => {
      setPage(currentPage())
      drawer.current?.close()
      window.scrollTo(0, 0)
      main.current?.focus()
    }
    window.addEventListener('hashchange', change)
    return () => window.removeEventListener('hashchange', change)
  }, [])
  useEffect(() => { document.title = page.label + ' · KERNELX' }, [page])
  return (
    <div className={collapsed ? 'shell compact' : 'shell'}>
      <aside className="sidebar"><Navigation/></aside>
      <dialog className="drawer" ref={drawer} aria-label="Navigation">
        <Navigation close={() => drawer.current?.close()}/>
      </dialog>
      <div className="workspace">
        <header className="flex items-center">
          <button className="desktop icon-button" aria-label="Toggle sidebar" aria-expanded={!collapsed} onClick={toggleSidebar}><PanelLeft size={18}/></button>
          <button className="mobile icon-button" aria-label="Open navigation" onClick={() => drawer.current?.showModal()}><Menu size={20}/></button>
          <div className="crumb flex items-center gap-3"><span>Workspace</span><ChevronRight size={14}/>{page.label}</div>
          <a href={repository} target="_blank" rel="noreferrer" className="repo flex items-center gap-2 ml-auto" aria-label="GitHub repository">
            <svg viewBox="0 0 24 24" width="18" fill="currentColor" aria-hidden="true"><path d="M12 .7a11.6 11.6 0 0 0-3.67 22.6c.58.1.79-.25.79-.56v-2.16c-3.23.7-3.91-1.37-3.91-1.37-.53-1.34-1.29-1.7-1.29-1.7-1.06-.72.08-.71.08-.71 1.17.08 1.79 1.2 1.79 1.2 1.04 1.78 2.72 1.27 3.38.97.1-.75.41-1.27.74-1.56-2.58-.29-5.29-1.29-5.29-5.74 0-1.27.46-2.31 1.2-3.12-.12-.3-.52-1.48.12-3.08 0 0 .98-.31 3.2 1.19a11.1 11.1 0 0 1 5.82 0c2.21-1.5 3.19-1.19 3.19-1.19.64 1.6.24 2.78.12 3.08.74.81 1.2 1.85 1.2 3.12 0 4.46-2.72 5.44-5.3 5.73.42.36.79 1.07.79 2.16v3.18c0 .31.21.67.8.55A11.6 11.6 0 0 0 12 .7Z"/></svg>
            <span>GitHub</span><ArrowUpRight size={14}/>
          </a>
        </header>
        <main ref={main} tabIndex={-1}>
          <div className="title-row flex items-center justify-between gap-3">
            <h1>{page.id === 'overview' ? 'System overview' : page.label}</h1>
            <div className="status flex items-center gap-2"><i/>Engine disconnected</div>
          </div>
          {page.id === 'overview' ? <Overview/> : page.id === 'events' ? <EventLog expanded/> : <ModulePreview id={page.id}/>}
        </main>
      </div>
      <Guide/>
    </div>
  )
}
