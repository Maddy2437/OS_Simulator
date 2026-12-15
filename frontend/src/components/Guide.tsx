import { useEffect, useRef } from 'react'
import { X, ArrowUpRight } from 'lucide-react'
import { scenarios } from '../pages/scenarios'
import { load, patch, useWorkspace } from '../store/workspace'
import { Processor } from './Processor'
import { repository } from '../pages/modules'

export function Guide() {
  const ready = useWorkspace((w) => w.phase === 'ready')
  const ref = useRef<HTMLDialogElement>(null)
  const open = useWorkspace((w) => w.guide)
  useEffect(() => {
    if (open) ref.current?.showModal()
    else if (ref.current?.open) ref.current.close()
  }, [open])
  return (
    <dialog
      className="guide"
      ref={ref}
      aria-labelledby="guide-title"
      onCancel={() => patch({ guide: false })}
    >
      <div className="row">
        <h2 id="guide-title">Inside the operating system</h2>
        <button className="icon push" aria-label="Close guide" onClick={() => patch({ guide: false })}>
          <X />
        </button>
      </div>
      <div className="guide-grid">
        <div>
          <Processor />
          <h3>Follow one event</h3>
          <p>Play advances in batches. Step moves one event at a time. Several events can share a tick.</p>
          <p>
            Try <strong>Time travel</strong>. Run to completion, seek to event 42 in Debugger, then step
            forward and back to inspect a dirty eviction.
          </p>
          <a
            className="link"
            target="_blank"
            rel="noreferrer"
            href={repository + '/blob/main/docs/DEMO_GUIDE.md'}
          >
            Open demo guide <ArrowUpRight />
          </a>
        </div>
        <div>
          <h3>Scenario library</h3>
          <p>Choosing a workload starts at zero and clears checkpoints and branches.</p>
          {scenarios.map((scenario) => (
            <button
              className="preset row"
              key={scenario.name}
              disabled={!ready}
              onClick={() => {
                patch({ guide: false })
                void load(scenario)
              }}
            >
              <span>{scenario.name}</span>
              <small className="push">
                {scenario.jobs.length} {scenario.jobs.length === 1 ? 'job' : 'jobs'}
              </small>
              <ArrowUpRight />
            </button>
          ))}
        </div>
      </div>
    </dialog>
  )
}
