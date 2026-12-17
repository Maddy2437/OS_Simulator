#!/usr/bin/env bash
# Run a command with Emscripten and CMake available, installing them first when missing.
# Usage: scripts/with-emsdk.sh <command> [args...]
# Used by frontend/package.json so a clean Linux build (for example Vercel) needs no preinstalled SDK.
# Needs python3 (with venv), curl and tar on the host. Safe to re-run after an interrupted install.
set -euo pipefail

EMSDK_VERSION="${EMSDK_VERSION:-4.0.20}"
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TOOLS="${KERNELX_TOOLS_DIR:-$ROOT/build-emsdk}"

# CMake 3.24+ is required by the root CMakeLists.txt; install it from PyPI when missing or too old.
cmake_ok() {
  command -v cmake >/dev/null 2>&1 &&
    [ "$(printf '3.24\n%s\n' "$(cmake --version | head -n1 | sed 's/[^0-9.]*\([0-9.]*\).*/\1/')" | sort -V | head -n1)" = "3.24" ]
}
if ! cmake_ok; then
  if [ ! -x "$TOOLS/venv/bin/cmake" ]; then
    echo "[with-emsdk] installing CMake into $TOOLS/venv" >&2
    mkdir -p "$TOOLS"
    python3 -m venv "$TOOLS/venv"
    "$TOOLS/venv/bin/python" -m pip install --quiet --disable-pip-version-check cmake
  fi
  export PATH="$TOOLS/venv/bin:$PATH"
fi

# Build tool for the CMake generator: prefer make, otherwise fall back to Ninja from PyPI.
if ! command -v make >/dev/null 2>&1 && ! command -v ninja >/dev/null 2>&1; then
  if [ ! -x "$TOOLS/venv/bin/ninja" ]; then
    echo "[with-emsdk] make not found; installing Ninja" >&2
    mkdir -p "$TOOLS"
    [ -x "$TOOLS/venv/bin/python" ] || python3 -m venv "$TOOLS/venv"
    "$TOOLS/venv/bin/python" -m pip install --quiet --disable-pip-version-check ninja
  fi
  export PATH="$TOOLS/venv/bin:$PATH"
fi
if ! command -v make >/dev/null 2>&1; then
  export CMAKE_GENERATOR="${CMAKE_GENERATOR:-Ninja}"
fi

# Emscripten: use the active SDK when one is already on PATH, otherwise install emsdk under $TOOLS.
if ! command -v emcc >/dev/null 2>&1 || ! command -v em-config >/dev/null 2>&1; then
  EMSDK_DIR="$TOOLS/emsdk"
  READY="$EMSDK_DIR/.kernelx-ready-$EMSDK_VERSION"

  if [ ! -f "$READY" ]; then
    # Fetch emsdk into a temporary directory and move it into place only when complete,
    # so an interrupted download never leaves a half-extracted emsdk behind.
    if [ ! -f "$EMSDK_DIR/emsdk.py" ]; then
      echo "[with-emsdk] downloading emsdk $EMSDK_VERSION" >&2
      rm -rf "$EMSDK_DIR" "$EMSDK_DIR.tmp"
      mkdir -p "$EMSDK_DIR.tmp"
      curl -fsSL --retry 3 "https://github.com/emscripten-core/emsdk/archive/refs/tags/$EMSDK_VERSION.tar.gz" |
        tar -xz --strip-components=1 -C "$EMSDK_DIR.tmp"
      mv "$EMSDK_DIR.tmp" "$EMSDK_DIR"
    fi
    # emsdk install/activate are idempotent: an interrupted run is resumed or redone here.
    # The marker is written only after both succeed, so a partial SDK is never trusted.
    echo "[with-emsdk] installing Emscripten $EMSDK_VERSION" >&2
    "$EMSDK_DIR/emsdk" install "$EMSDK_VERSION" >&2
    "$EMSDK_DIR/emsdk" activate "$EMSDK_VERSION" >&2
    touch "$READY"
  fi

  set +u
  # shellcheck disable=SC1091
  EMSDK_QUIET=1 source "$EMSDK_DIR/emsdk_env.sh" >/dev/null
  set -u
  command -v emcc >/dev/null 2>&1 && command -v em-config >/dev/null 2>&1 || {
    echo "[with-emsdk] Emscripten is still not on PATH after activation" >&2
    exit 1
  }
fi

exec "$@"