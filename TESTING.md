# Testing KERNELX

## Native targets

Run from the repository root in a POSIX shell with CMake 3.24+, a C++20 compiler and Make.

```bash
for mode in Debug Release; do
  cmake -S . -B "build-$mode" -DCMAKE_BUILD_TYPE="$mode" &&
  cmake --build "build-$mode" --parallel 4 &&
  ctest --test-dir "build-$mode" --output-on-failure &&
  "./build-$mode/engine/kernelx_demo" || exit 1
done
```

To skip the GoogleTest dependency, configure a separate build with
`cmake -S . -B build-core -DBUILD_TESTING=OFF -DCMAKE_BUILD_TYPE=Release` and run
`cmake --build build-core`. For offline tests use a local GoogleTest CMake package
or pass `-DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=/absolute/path/to/googletest` pointing
to the unpacked source.

| Suite | Cases | Checks |
| --- | ---: | --- |
| Clock | 5 | Start, relative/absolute movement, reset, invalid movement, overflow |
| Event | 2 | Sequence, payload type, PID and timestamp validation |
| Queue | 5 | Size, empty reads, order, stable ties, failed insertion, reset |
| Engine | 7 | Idle state, scheduling, step, drain, history, past and present, reset, determinism |

The determinism case compares three runs of 500 events across 17 ticks against
an independently stable-sorted reference. This is a correctness check, not a benchmark.

## Browser checks

Run `npm ci` and `npm run build` in `frontend/`. The build runs TypeScript before Vite.
For optional smoke checks use a Python environment with Playwright and Chromium.
The following commands start at the repository root.

```bash
python3 -m venv .venv
. .venv/bin/activate
python -m pip install playwright
python -m playwright install chromium
python frontend/tests/smoke.py
```

If a compatible browser is installed, set `CHROMIUM_PATH` to its absolute executable
path instead of downloading another copy. The script serves only the built
`frontend/dist/` folder on an ephemeral loopback port. At 1440×960, 1024×768,
390×844 and 320×690 it checks navigation, clipboard access, disconnected state,
hash-based refresh, overflow and browser exceptions. It does not test an engine
connection. WASM, Vitest and cross-browser integration remain future work.
