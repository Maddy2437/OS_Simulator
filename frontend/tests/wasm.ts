import { readFileSync } from 'node:fs'
import { pathToFileURL } from 'node:url'
import { resolve } from 'node:path'
import type { Factory } from '../src/services/types'

// Load the generated ES module directly, bypassing Vite's static asset transform.
export async function createSession() {
  const url = pathToFileURL(resolve('public/engine/kernelx.mjs')).href
  const factory: Factory = (await import(/* @vite-ignore */ url)).default
  const m = await factory({ wasmBinary: readFileSync(resolve('public/engine/kernelx.wasm')) })
  return new m.Session()
}
