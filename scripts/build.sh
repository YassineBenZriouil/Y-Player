#!/usr/bin/env bash
# One-command build on macOS/Linux: configure, build, run tests (POSIX twin of scripts/build.cmd).
#   scripts/build.sh [debug|release|ci] [run] [exe]
# "ci" = Release + unit tests (what GitHub Actions runs on macOS/Linux; the libmpv integration test is
# excluded until the macOS/Linux video output exists). "run" launches the app after a green build.
# "exe" builds only the app and skips the tests (used by ./build.sh).
# Dependencies come from the system package manager: see `python3 scripts/fetch_deps.py`.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
MODE="debug"
RUN=""
EXEONLY=""
for arg in "$@"; do
  case "$arg" in
    run) RUN=1 ;;
    exe) EXEONLY=1 ;;
    *) MODE="$arg" ;;
  esac
done

case "$(uname -s)" in
  Darwin) OS="mac" ;;
  Linux) OS="linux" ;;
  *) echo "error: unsupported OS $(uname -s); on Windows use scripts\\build.cmd" >&2; exit 1 ;;
esac

case "$MODE" in
  debug) PRESET="$OS-debug"; CTEST_ARGS=() ;;
  release) PRESET="$OS-release"; CTEST_ARGS=() ;;
  ci) PRESET="$OS-release"; CTEST_ARGS=(-LE integration) ;;
  *) echo "error: unknown mode '$MODE' (debug|release|ci)" >&2; exit 1 ;;
esac

for tool in cmake ninja; do
  if ! command -v "$tool" >/dev/null 2>&1; then
    echo "error: $tool not found." >&2
    python3 "$ROOT/scripts/fetch_deps.py" >&2 || true
    exit 1
  fi
done

cd "$ROOT"
cmake --preset "$PRESET"
if [[ -n "$EXEONLY" ]]; then
  cmake --build --preset "$PRESET" --target y-player
else
  cmake --build --preset "$PRESET"
  ctest --preset "$PRESET" --output-on-failure ${CTEST_ARGS[@]+"${CTEST_ARGS[@]}"}
fi

if [[ "$OS" == "mac" ]]; then
  APP="$ROOT/build/$PRESET/bin/Y-Player.app"
else
  APP="$ROOT/build/$PRESET/bin/Y-Player"
fi
echo
echo "Build OK: $APP"
if [[ -n "$RUN" ]]; then
  if [[ "$OS" == "mac" ]]; then
    open -n "$APP"
  else
    nohup "$APP" >/dev/null 2>&1 &
  fi
fi
