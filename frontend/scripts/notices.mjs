import { execFileSync } from 'node:child_process'
import { readFileSync, writeFileSync } from 'node:fs'
import { join } from 'node:path'

const sdk = execFileSync('em-config', ['EMSCRIPTEN_ROOT'], { encoding: 'utf8' }).trim()
const packages = [
  'react',
  'react-dom',
  'scheduler',
  'zustand',
  'lucide-react',
  'tailwindcss',
  'vite',
  '@fontsource-variable/inter',
  '@fontsource/ibm-plex-mono',
]
const notice = (name, file) => name + '\n\n' + readFileSync(file, 'utf8').trim()
const sections = [
  notice('KERNELX', '../LICENSE'),
  notice('Emscripten', join(sdk, 'LICENSE')),
  ...packages.map((name) =>
    notice(name, join('node_modules', name, name === 'vite' ? 'LICENSE.md' : 'LICENSE')),
  ),
]
writeFileSync('dist/NOTICE.txt', sections.join('\n\n--------------------\n\n') + '\n')
