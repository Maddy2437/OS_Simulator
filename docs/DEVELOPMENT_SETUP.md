# Development setup

## Verified environment

The local release check ran on Debian GNU/Linux 13 with Git 2.56.1, GCC 14.2.0, CMake 3.31.6, Make, Python 3.12.16, Node 24.24.0, npm 11.21.3 and Emscripten reporting 4.0.20-git. The project requires C++20 and CMake 3.24 or newer. GitHub Actions uses Ubuntu 24.04, Python 3.12, Node 24 and SDK 4.0.20. These are tested targets, not a promise about other compilers. Windows and WSL have no separate validation results.

Install the native toolchain, Git, CMake, Make, Node 24 with npm and Python 3.12. Use [the SDK activation instructions](WASM_INTEGRATION.md) for Emscripten 4.0.20. Activate it in each new shell. Ensure Node 24 remains selected after activation. The scenario runner imports erasable TypeScript directly.

## Native build

```bash
git clone https://github.com/Maddy2437/OS_Simulator.git
cd OS_Simulator
cmake -S . -B build-ci -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DKERNELX_BUILD_BENCHMARKS=ON
cmake --build build-ci --parallel 4
ctest --test-dir build-ci --output-on-failure --no-tests=error
python3 engine/tests/scheduling_oracle.py build-ci/engine/kernelx_schedule
python3 engine/tests/paging_oracle.py build-ci/engine/kernelx_paging
build-ci/engine/kernelx_schedule --scenario A --compare
build-ci/engine/kernelx_paging --belady
build-ci/engine/kernelx_debugger_demo
```

CMake looks for GTest 1.12 or newer and otherwise downloads a hash-checked 1.15.2 source archive. For a local source cache add `-DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=/absolute/path/to/googletest` to configuration. Use different directories for native and Emscripten builds.

## Browser workspace

From the repository root in a shell with the SDK active, run

```bash
emcc --version
node --version
cd frontend
npm ci
npm run wasm
npm run dev
```

Open the local HTTP URL printed by Vite. Stop with Ctrl+C. For a production rehearsal from the frontend directory run

```bash
npm run lint
npm run typecheck
npm test
npm run build
node ../scenarios/verify.mjs
npm run preview
```

A fresh build creates the worker and engine assets automatically. A missing `em-config` at postbuild means the SDK environment is incomplete. The static directory is `frontend/dist`. See [deployment](DEPLOYMENT.md) for serving it without Node.

## Reproduce the validation jobs

From the repository root, with Python virtual environments available, run

```bash
python3 -m venv .venv
source .venv/bin/activate
python -m pip install clang-format==19.1.7 playwright==1.62.0
python -m playwright install --with-deps chromium
bash scripts/ci.sh
python frontend/tests/site.py
```

Installing browser system libraries can require administrator rights. Use `CHROMIUM_PATH` only to select an existing compatible executable. The browser tests launch their own local server. The [workflow](../.github/workflows/qa.yml) also builds a separate non-PIE Debug target with address, leak and undefined behavior checks. See [final results](FINAL_VALIDATION_REPORT.md).
