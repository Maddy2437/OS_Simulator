#!/usr/bin/env bash
# Run from any working directory with emcc, Node 24 and Playwright available.
set -euo pipefail
cd "$(dirname "$0")/.."
clang-format --dry-run --Werror \
  --style='{BasedOnStyle: LLVM, IndentWidth: 4, ColumnLimit: 110, PointerAlignment: Left}' \
  engine/tests/system_tests.cpp engine/benchmarks/system_benchmark.cpp

cmake -S . -B build-ci -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON \
  -DKERNELX_BUILD_BENCHMARKS=ON "$@"
cmake --build build-ci --parallel "${JOBS:-4}"
ctest --test-dir build-ci --output-on-failure --no-tests=error
python3 engine/tests/scheduling_oracle.py build-ci/engine/kernelx_schedule
python3 engine/tests/paging_oracle.py build-ci/engine/kernelx_paging
build-ci/engine/kernelx_debugger_demo
build-ci/engine/kernelx_system_benchmark

cd frontend
npm ci --no-audit --no-fund
npm run lint
npm run typecheck
npm run wasm
npm test
npm run build
cmp public/engine/kernelx.wasm dist/engine/kernelx.wasm
cmp public/engine/kernelx.mjs dist/engine/kernelx.mjs
node ../scenarios/verify.mjs
node tests/bench.mjs
python3 tests/smoke.py
python3 tests/acceptance.py
python3 tests/scale.py
