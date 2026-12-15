import { useCallback, useLayoutEffect, useRef } from 'react'
import { message, patch } from '../store/workspace'

// Inspection replies are only meaningful for the inputs and view that requested them.
export function useInspection<T>(accept: (result: T) => void) {
  const generation = useRef(0)
  const invalidate = useCallback(() => {
    generation.current++
  }, [])
  useLayoutEffect(() => invalidate, [invalidate])
  async function inspect(request: Promise<T>) {
    const ticket = ++generation.current
    try {
      const result = await request
      if (ticket === generation.current) accept(result)
    } catch (error) {
      if (ticket === generation.current) patch({ error: message(error) })
    }
  }
  return { inspect, invalidate }
}
