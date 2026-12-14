import { useEffect, useRef, useState } from 'react'
import { ArrowUpRight, Check, Copy, X } from 'lucide-react'
import { repository } from '../pages/modules'
import { useWorkspace } from '../store/workspace'

const commands = `git clone ${repository}.git
cd OS_Simulator
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
./build/engine/kernelx_demo`

export function Guide() {
  const ref = useRef<HTMLDialogElement>(null)
  const { guide, setGuide } = useWorkspace()
  const [copyStatus, setCopyStatus] = useState('Copy commands')
  useEffect(() => {
    const dialog = ref.current!
    if (guide) {
      setCopyStatus('Copy commands')
      dialog.showModal()
    } else dialog.close()
  }, [guide])
  async function copy() {
    try {
      await navigator.clipboard.writeText(commands)
      setCopyStatus('Copied')
    } catch {
      setCopyStatus('Select the commands to copy manually')
    }
  }
  return (
    <dialog ref={ref} aria-labelledby="guide-title" onCancel={() => setGuide(false)}>
      <div className="flex items-center justify-between gap-3">
        <h2 id="guide-title">Run the native demo</h2>
        <button className="icon-button" aria-label="Close guide" onClick={() => setGuide(false)}><X size={19}/></button>
      </div>
      <p>Use Git, CMake 3.24+ and a C++20 compiler in a Linux or macOS terminal. The first test build may download GoogleTest.</p>
      <pre><code>{commands}</code></pre>
      <button className="secondary" onClick={copy}>{copyStatus === 'Copied' ? <Check/> : <Copy/>}<span aria-live="polite">{copyStatus}</span></button>
      <p>The demo pauses at tick 5 and resumes to show how a timer and I/O completion share tick 8. It runs separately from this dashboard. Browser integration is planned.</p>
      <a className="text-link" href={repository + '#readme'} target="_blank" rel="noreferrer">Read the project documentation <ArrowUpRight/></a>
    </dialog>
  )
}
