import { create } from 'zustand'

type Workspace = {
  collapsed: boolean
  toggleSidebar: () => void
  guide: boolean
  setGuide: (open: boolean) => void
}

// Only UI preferences live here. Simulation state will come from the engine.
export const useWorkspace = create<Workspace>((set) => ({
  collapsed: false,
  toggleSidebar: () => set(({ collapsed }) => ({ collapsed: !collapsed })),
  guide: false,
  setGuide: (guide) => set({ guide }),
}))
