# AGENTS.md

## Platforms (ADR-020)
Windows (MSVC), macOS (AppleClang, Homebrew deps) and Linux (GCC/Clang, distro deps + Qt ≥ 6.9) are supported targets. macOS builds and passes the unit tests; the Linux build and the Windows build after the port were first checked only by CI (see `TO_MAC.md` for the current status). On macOS/Linux video goes through mpv's OpenGL render API into a `QOpenGLWidget` (ADR-022); Windows keeps the native-window D3D11 path (ADR-003). Windows behaviour is the reference; keep its code paths unchanged unless the change is meant for Windows too. MSVC `/W4 /WX` and clang-tidy (Windows CI) can only be checked on Windows/CI.

## Commands — Windows (run from repo root, `cmd.exe`)
- `build`            — Release `.exe` only, no tests; aborts if Y-Player.exe is running (Windows locks the exe)
- `run`              — launch the built exe; forwards file/playlist args
- `build-run`        — build then run
- `scripts\build.cmd [debug|release|relwithdebinfo|ci] [run] [exe]` — fetch deps → configure → build → ctest (`exe` = app only, no tests)
- `scripts\build.cmd ci` — what GitHub Actions runs: Release + clang-tidy (warnings-as-errors) + tests
- `ctest --preset debug -LE integration` — fast unit tests only
- `ctest --preset debug -L integration`  — only the libmpv playback test

First build downloads pinned Qt 6.9.3 + libmpv into `deps/` (gitignored). Requires Python ≥3.10 and VS Build Tools with the C++ workload. Presets: `debug`, `release`, `relwithdebinfo`, `ci`.

## Commands — macOS / Linux (run from repo root)
- Dependencies: `python3 scripts/fetch_deps.py` prints them (macOS: `brew install qt mpv ninja pkgconf`; Linux: `libmpv-dev`, `ninja-build`, `pkg-config`, GL/xkbcommon dev packages, Qt ≥ 6.9 — set `CMAKE_PREFIX_PATH` for a non-system Qt).
- `./build.sh` — Release app only, no tests (`build/<os>-release/bin/Y-Player.app` on macOS, `.../Y-Player` on Linux)
- `./run.sh [files]` — launch the built Release app; `./build-run.sh [files]` — both
- `scripts/build.sh [debug|release|ci] [run] [exe]` — configure → build → ctest (`ci` = Release + unit tests, what GitHub Actions runs)
- `ctest --preset mac-debug -LE integration` (or `linux-debug`) — unit tests; they run with `QT_QPA_PLATFORM=offscreen`
- `ctest --preset mac-debug -L integration` — the libmpv playback test. On macOS it uses the `cocoa` plugin (OpenGL) as a background-only process that never creates a window or takes focus; on Linux it stays on `offscreen` and skips when no GL context (X display) is available. Muted.
- Presets: `mac-debug`, `mac-release`, `linux-debug`, `linux-release`. Build dirs stay under `build/` (gitignored).

## Running one test
`ctest --preset <preset>` handles the environment. To run a single exe directly on Windows, use `build\<preset>\bin\tst_<name>.exe` and first put `deps\qt\6.9.3\msvc2022_64\bin` on `PATH` and set `QT_PLUGIN_PATH` to that install's `plugins`. On macOS/Linux: `QT_QPA_PLATFORM=offscreen build/<preset>/bin/tst_<name>`, except `tst_mpvengine` on macOS, which needs `QT_QPA_PLATFORM=cocoa` (with `offscreen` it has no OpenGL and skips).

## Code conventions that differ from Qt defaults
- `QT_NO_KEYWORDS` is defined for every target (`cmake/YpTargetDefaults.cmake`) → use `Q_EMIT` / `Q_SIGNALS` / `Q_SLOTS`, **not** `emit` / `signals` / `slots`.
- Every target compiles with `/W4 /WX /permissive- /utf-8` (MSVC) or `-Wall -Wextra -Werror` (Clang/GCC); clang-tidy runs with `WarningsAsErrors: '*'` under the Windows `ci` preset (`.clang-tidy`). A helper used on one platform only must sit inside the same `#if`, or unused-function warnings fail the other builds.
- Platform differences use `Q_OS_WIN` / `Q_OS_MACOS` (else Linux). Keep existing `tr()` strings byte-identical (the French `.ts` keys on them); add new strings in the non-Windows branch instead.
- Qt APIs newer than 6.9 (the Windows pin) need a `QT_VERSION_CHECK` guard.
- `.cmd`/`.bat` files must stay CRLF and `.sh` files LF (`.gitattributes`) — cmd.exe mis-parses LF batch files, POSIX shells reject CRLF.
- `.prettierrc.js` (4-space, single quotes) applies to TS/i18n/scripts, not C++.

## Architecture (targets and boundaries)
- `app/` → `y-player`: entrypoint (`main.cpp`), logging setup, bench mode.
- `ui/` → `yp_ui`: Qt Widgets only. Talks to playback **only** through `IPlaybackEngine` (`core/PlaybackEngine.h`) — never to libmpv directly.
- `engine/mpv/` → `yp_engine_mpv`: `MpvEngine` implements `IPlaybackEngine` (ADR-001/003). On macOS/Linux it also holds the render-API code (`MpvRenderContext`, `MpvGlWidget`, ADR-022), handed to the UI as a plain `QWidget` by `IPlaybackEngine::createVideoWidget()`; `app/main.cpp` must call `MpvEngine::setDefaultSurfaceFormat()` before `QApplication` there.
- `core/` → `yp_core`: pure logic (state machine, playlist, settings, resume, bookmarks); no Qt Widgets.
- `platform/` → `yp_platform` (ADR-021): neutral headers `platform/{SystemInfo,WindowStyle,FileAssociations}.h`; implementations in `platform/win/` (Win32/DXGI), `platform/mac/` (Objective-C++ `.mm`: Cocoa, Metal, LaunchServices) and `platform/linux/` (`/proc`, `/sys`, `xdg-mime`), selected in `platform/CMakeLists.txt`. Never include `platform/<os>/` files from outside `platform/`.
- `tests/` registered via `yp_add_test` in `tests/CMakeLists.txt`; `tst_mpvengine` is labeled `integration` (600 s timeout) and **skips** (does not fail) when no video output exists (no D3D11 on Windows, no OpenGL context on Linux). Test media is committed in `tests/media/` and regenerated by `tests/media/generate.sh` (ADR-013).

## Sources of truth (read before changing behavior)
- `context/ARCHITECTURE.md`, `context/DECISIONS.md` (numbered ADRs — cite them in commits/PRs), `context/TESTING.md`, `context/PHASES.md`, `context/ROADMAP.md`, `TO_MAC.md` (macOS/Linux port status and what is still open).
- `context/INIT.md` §12 is the canonical default shortcut list; `tst_shortcutmap` asserts the code matches it.
- Runtime data lives in `%LOCALAPPDATA%\Y-Player` / `~/Library/Application Support/Y-Player` / `~/.local/share/Y-Player` (ADR-014). Never point tests or smoke runs at the real one. `i18n/` holds `yplayer_fr.ts` + `fill_fr.py` (English + French).
