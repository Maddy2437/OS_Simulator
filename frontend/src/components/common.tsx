import type { ReactNode } from 'react'
import { ArrowUpRight, ChevronLeft, ChevronRight, type LucideIcon } from 'lucide-react'
import type { Lifecycle } from '../services/types'

const palette = ['#46dfac', '#74afff', '#b59afa', '#ffbb69', '#fb879f', '#54d5e9', '#d0dc6f', '#fc966f']
export const color = (id: number) => palette[(id - 1) % palette.length]
export const pid = (id: number | null) => (id ? 'P' + id : '—')
export const percent = (v: number) => Number(v.toFixed(1)) + '%'
export function Pid({ id }: { id: number | null }) {
  return id ? (
    <span className="pid">
      <i style={{ background: color(id) }} />
      {pid(id)}
    </span>
  ) : (
    <>—</>
  )
}
export function Badge({ state }: { state: Lifecycle }) {
  return (
    <span className={'badge ' + state}>
      <i />
      {state}
    </span>
  )
}
export function Panel({
  title,
  icon: Icon,
  actions,
  children,
  extra = '',
}: {
  title: string
  icon?: LucideIcon
  actions?: ReactNode
  children: ReactNode
  extra?: string
}) {
  return (
    <section className={'panel ' + extra}>
      <div className="panel-title row">
        <h2>
          {Icon && <Icon />}
          {title}
        </h2>
        {actions && <div className="row push">{actions}</div>}
      </div>
      {children}
    </section>
  )
}
export function Link({ to, children }: { to: string; children: ReactNode }) {
  return (
    <a className="link" href={'#' + to}>
      {children}
      <ArrowUpRight />
    </a>
  )
}
export function Table({ headers, children }: { headers: string[]; children: ReactNode }) {
  return (
    <div className="scroll">
      <table>
        <thead>
          <tr>
            {headers.map((h) => (
              <th key={h} scope="col">
                {h}
              </th>
            ))}
          </tr>
        </thead>
        <tbody>{children}</tbody>
      </table>
    </div>
  )
}
export function Pager({
  page,
  total,
  change,
}: {
  page: number
  total: number
  change: (page: number) => void
}) {
  return total > 1 ? (
    <div className="pager row">
      <button className="icon" disabled={!page} aria-label="Previous page" onClick={() => change(page - 1)}>
        <ChevronLeft />
      </button>
      Page {page + 1} of {total}
      <button
        className="icon"
        disabled={page >= total - 1}
        aria-label="Next page"
        onClick={() => change(page + 1)}
      >
        <ChevronRight />
      </button>
    </div>
  ) : null
}
export const Empty = ({ children }: { children: ReactNode }) => <p className="empty">{children}</p>
export function Stats({ items }: { items: [string, ReactNode][] }) {
  return (
    <dl className="stats">
      {items.map(([label, value]) => (
        <div key={label}>
          <dt>{label}</dt>
          <dd>{value ?? '—'}</dd>
        </div>
      ))}
    </dl>
  )
}
