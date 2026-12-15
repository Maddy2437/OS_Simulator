# WebAssembly build and loading

## Prerequisites

The tested Linux build used CMake 3.31.6, Make, Python 3, Node.js 24.24.0,
npm 11.21.3 and Emscripten 4.0.20. Use CMake 3.24 or newer. On Windows,
run the commands in WSL with the Linux tools installed. Install Git, Node 24,
Python 3, CMake, Make and a native build toolchain first.

If `emcc` is unavailable, one setup option is to install the Emscripten SDK
alongside the existing project. From its parent directory run

```bash
git clone https://github.com/emscripten-core/emsdk.git
cd emsdk
./emsdk install 4.0.20
./emsdk activate 4.0.20
source ./emsdk_env.sh
cd ../OS_Simulator
emcc --version
node --version
cmake --version
```

Source `emsdk_env.sh` again in a fresh shell. Check that the selected
Node version satisfies the frontend dependencies. The Day 8 verification
used the corresponding Emscripten release binaries with the local Node runtime.

## Application

From the repository root run

```bash
cd frontend
npm ci
npm run dev
```

Open the HTTP URL printed by Vite. To verify and serve a production build
from the frontend directory run

```bash
npm run typecheck
npm test
npm run build
npm run preview
```

`npm run dev`, `npm test` and `npm run build` each invoke `npm run wasm`
first. This incrementally builds the following target from the repository root.

```bash
emcmake cmake -S . -B build-wasm -DBUILD_TESTING=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build-wasm --target kernelx_web --parallel 4
```

Use a separate CMake build directory for native GoogleTests.
After C++ edits run `npm run wasm` in `frontend` and reload the browser.
Hot module replacement alone does not recompile C++.

## Artifacts and lifecycle

[The target](../bindings/wasm/CMakeLists.txt) links `kernelx_engine` with
Embind and C++ exceptions, enables memory growth and emits an ES module for
worker and Node environments. Tests and demos stay out of the browser bundle.

CMake writes `kernelx.mjs` and `kernelx.wasm` to `frontend/public/engine/`.
Vite copies both into `frontend/dist/engine/`. Generated files are ignored by
Git. A fresh source checkout needs Emscripten to build them. A built static
site needs only the contents of `dist`, including the worker, JS, WASM and fonts.
Serve the ES module as JavaScript and the binary as `application/wasm`.
Use HTTP or HTTPS. Opening the index as a file can block worker loading.

Use a modern browser with WebAssembly, module workers, dynamic imports,
native dialogs, SVG and ES2022. Chromium 158 was exercised. Other engines
remain unverified. Allow same-origin workers and WebAssembly compilation
in the site's content policy.

The worker imports the module using the document base URL and caches the
initialization promise. Reset rebuilds the native scenario in the existing
session. A failed startup displays an offline message and disables playback.
If startup fails, check the browser network panel for the two engine files,
verify the MIME types and rebuild from the project root. An HTML fallback
served for a missing module will fail to initialize.

See [the contract](ENGINE_INTERFACE.md) and [validation](FRONTEND_TESTING.md).
