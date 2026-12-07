#!/usr/bin/env bash
# Runs the already-built Y-Player (Release). Any arguments (files, playlists) are passed through.
# POSIX twin of run.cmd.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
if [[ "$(uname -s)" == "Darwin" ]]; then
  APP="$ROOT/build/mac-release/bin/Y-Player.app"
  if [[ ! -d "$APP" ]]; then
    echo "Y-Player is not built yet. Run ./build.sh first." >&2
    exit 1
  fi
  if [[ $# -gt 0 ]]; then open -n "$APP" --args "$@"; else open -n "$APP"; fi
else
  EXE="$ROOT/build/linux-release/bin/Y-Player"
  if [[ ! -x "$EXE" ]]; then
    echo "Y-Player is not built yet. Run ./build.sh first." >&2
    exit 1
  fi
  nohup "$EXE" "$@" >/dev/null 2>&1 &
fi
