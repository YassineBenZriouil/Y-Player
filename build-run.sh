#!/usr/bin/env bash
# Builds Y-Player, then runs it. Any arguments (files, playlists) are passed to the player.
# POSIX twin of build-run.cmd.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
"$ROOT/build.sh"
exec "$ROOT/run.sh" "$@"
