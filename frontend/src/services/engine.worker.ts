import type { Factory, Request, Response, Session } from './types'

let session: Promise<Session> | undefined
async function initialize(url: string) {
  const factory: Factory = (await import(/* @vite-ignore */ url)).default
  const module = await factory()
  return new module.Session()
}

self.onmessage = async ({ data: { id, command, url } }: MessageEvent<Request>) => {
  let result: Response
  try {
    session ??= initialize(url)
    const native = await session
    result = { id, reply: native.request(command.op, command) }
  } catch (error) {
    result = { id, reply: { ok: false, code: 'LOAD', message: String(error) } }
  }
  self.postMessage(result)
}
