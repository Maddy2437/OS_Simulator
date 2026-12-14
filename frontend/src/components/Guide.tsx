import { useEffect, useRef } from 'react'
import { X, ArrowUpRight } from 'lucide-react'
import { patch, useWorkspace } from '../store/workspace'
import { Processor } from './Processor'
import { repository } from '../pages/modules'

export function Guide() {
  const ref = useRef<HTMLDialogElement>(null)
  const open = useWorkspace((w) => w.guide)
  useEffect(() => {
    if (open) ref.current?.showModal()
    else if (ref.current?.open) ref.current.close()
  }, [open])
  return (
    <dialog ref={ref} aria-labelledby="guide-title" onCancel={() => patch({ guide: false })}>
      <div className="row">
        <h2 id="guide-title">Inside the operating system</h2>
        <button className="icon push" aria-label="Close guide" onClick={() => patch({ guide: false })}>
          <X />
        </button>
      </div>
      <Processor />
      <p>
        The opening workload is paused at tick 24. Reset to begin at zero, or select another scenario. A new
        workload replaces all checkpoints and branches.
      </p>
      <p>
        Play runs groups of events. Step advances a single event. Several events may share a tick. The double
        arrow runs to completion.
      </p>
      <p>
        Try Time travel. Run to completion, open Debugger and seek to event 42. Step forward to see a dirty
        page evicted, then step back to restore it.
      </p>
      <a
        className="link"
        target="_blank"
        rel="noreferrer"
        href={repository + '/blob/main/docs/USER_GUIDE.md'}
      >
        Open user guide <ArrowUpRight />
      </a>
    </dialog>
  )
}
