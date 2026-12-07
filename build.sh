#!/usr/bin/env bash
# Builds the Y-Player app (Release) without running the tests. POSIX twin of build.cmd.
# Unlike Windows, macOS/Linux let the build replace the binary of a running player.
set -euo pipefail
exec "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/scripts/build.sh" release exe
