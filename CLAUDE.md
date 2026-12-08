# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## What it is

Y-Player: a desktop video player for Windows, macOS and Linux. C++20, Qt 6 Widgets, libmpv (with FFmpeg and libplacebo underneath), CMake presets + Ninja, Qt Test + CTest. GPL-3.0-or-later (`context/LICENSES.md`). Author: Yassine Ben Zriouil.

- **Windows:** MSVC (VS 2026 Build Tools), Qt **6.9.3** and libmpv pinned and fetched into `deps/` (gitignored) by `scripts/fetch_deps.py`.
- **macOS:** AppleClang, Homebrew `qt mpv ninja pkgconf` (whatever Homebrew ships; newer than 6.9). Apple silicon is the packaged target.
- **Linux:** GCC or Clang, the distro's `libmpv-dev`, Qt ≥ 6.9 (`find_package(Qt6 6.9 …)` in `CMakeLists.txt`). CI installs Qt 6.9.3 with aqtinstall (Ubuntu 24.04's apt Qt is 6.4).
- Version: `project(YPlayer VERSION x.y.z)` in `CMakeLists.txt`, exposed as `YP_VERSION` (`cmake/YpTargetDefaults.cmake`).

`AGENTS.md` is the operational reference (all commands, packaging steps, single-test recipes); keep this file consistent with it. Long-form docs: `context/ARCHITECTURE.md`, `context/DECISIONS.md` (ADR-001..025, cite them in commits), `context/TESTING.md`, `context/PHASES.md`, `context/ROADMAP.md`, `TO_MAC.md` (port status). `context/INIT.md` §12 is the canonical default shortcut list (`tst_shortcutmap` checks it).

## Rules

- Work directly on `main`. Never create branches (no `git checkout -b`, `git switch -c`, worktrees).
- Markdown files use uppercase names (`ARCHITECTURE.md`, `TO_MAC.md`).
- Never put an e-mail address anywhere (code, docs, metadata, commit text).
- The app UI links only to https://ybz.vercel.app for credits (About box, `app/main.cpp`). Never a GitHub or repository link inside the app. (The README may link the repo.)
- Windows behaviour is the reference: keep Windows code paths unchanged unless the change is meant for Windows too.

## Commands

Windows (`cmd.exe`, repo root): `build` (Release exe, no tests), `run [files]`, `build-run`, `scripts\build.cmd [debug|release|relwithdebinfo|ci] [run] [exe]`. Presets `debug`, `release`, `relwithdebinfo`, `ci` (Release + clang-tidy). Needs Python ≥ 3.10 and VS Build Tools with the C++ workload.

macOS / Linux (repo root): `python3 scripts/fetch_deps.py` prints the dependency steps. `scripts/build.sh [debug|release|ci] [run] [exe]` configures, builds and runs ctest (`ci` = Release + unit tests only). Presets `mac-debug`, `mac-release`, `linux-debug`, `linux-release`; build dirs `build/<preset>/` (all presets export `compile_commands.json`). `./build.sh` builds the Release app only.

Tests:
- `ctest --preset <preset> -LE integration` — unit tests (`QT_QPA_PLATFORM=offscreen`, set by `tests/CMakeLists.txt`).
- `ctest --preset <preset> -L integration` — `tst_mpvengine`, real libmpv playback, muted, 600 s timeout. On macOS ctest runs it on the `cocoa` plugin (the only one with OpenGL) with `QT_MAC_DISABLE_FOREGROUND_APPLICATION_TRANSFORM=1`, and the test sets `AA_PluginApplication`: a background-only process, no Dock icon, no window, never takes focus; it renders into an offscreen FBO and grabs `MpvGlWidget` unshown. On Linux it stays `offscreen` and skips without a GL context. On Windows it presents into a small native window and skips without D3D11. Run directly: `QT_QPA_PLATFORM=cocoa build/mac-debug/bin/tst_mpvengine`; other tests `QT_QPA_PLATFORM=offscreen build/<preset>/bin/tst_<name>`.
- CI never runs the integration test (Windows sets `YP_SKIP_INTEGRATION=1`; `scripts/build.sh ci` passes `-LE integration`).

clang-tidy (`.clang-tidy`, `WarningsAsErrors: '*'`) runs as a build step only under the Windows `ci` preset (`YP_CLANG_TIDY=ON`). Locally on macOS, check changed files with `$(brew --prefix llvm)/bin/clang-tidy -p build/mac-debug <file>`. Homebrew LLVM is newer than CI's and has checks CI doesn't flag (e.g. `bugprone-throwing-static-initialization`): fix those in new code only, don't churn existing code for them.

## Before committing

1. Clean build with warnings as errors (`-Wall -Wextra -Werror`; MSVC `/W4 /WX /permissive- /utf-8`).
2. `ctest` green (unit tests; the integration test too when touching `engine/` or video output).
3. clang-tidy clean on every changed `.cpp`/`.h`.
4. CI green on all three OSes (`.github/workflows/ci.yml`: `windows-2025`, `macos-latest` arm64, `ubuntu-24.04`, `fail-fast: false`). MSVC `/W4 /WX` and the CI clang-tidy only run there.

## Architecture

Static libraries linked into one executable; no plugins or extra processes.

- `app/` → `y-player` (`Y-Player.exe` / `Y-Player.app` / `Y-Player`): `main.cpp` (composition root, logging, translator, window icon, About text, `--version`), `BenchMode.*` (`--bench-report`, ADR-012), `Info.plist.in` (bundle id `com.ybz.yplayer`), `y-player.rc`, `resources/` (icons).
- `ui/` → `yp_ui`: Qt Widgets. `MainWindow.cpp` + `MainWindowMenus.cpp`, `VideoWidget`, `WelcomeView`, `SeekSlider` (`TrackSlider` + `SeekSlider`), `PlaylistModel`/`PlaylistPanel`, `SettingsDialog`, `DiagnosticsDialog`, `ShortcutMap`/`ShortcutDialog`, `SubtitleStyleDialog`, `Theme`, `YbzTokens.h`, `Icons` + `icons/*.svg`.
- `engine/mpv/` → `yp_engine_mpv`: `MpvEngine` implements `IPlaybackEngine`; `MpvInfo` (loaded libmpv version); non-Windows only: `MpvRenderContext`, `MpvGlWidget`.
- `core/` → `yp_core`: Qt Core only (no Gui/Widgets): `PlaybackEngine.h` (`yp::IPlaybackEngine`), `PlaybackStateMachine`, `Playlist`, `PlaylistIO` (M3U/M3U8/PLS), `RecentFiles`, `ResumeStore`, `Bookmarks`, `Adjustments`, `EngineSettings`, `PlayerSettings`, `TimeFormat`, `Logging`.
- `platform/` → `yp_platform` (ADR-021): neutral headers `SystemInfo.h`, `WindowStyle.h`, `FileAssociations.h` in `yp::platform`; implementations in `win/` (Win32, DXGI), `mac/` (`.mm`, ARC: Cocoa, Metal, LaunchServices), `linux/` (`/proc`, `/sys`, `xdg-mime`), picked in `platform/CMakeLists.txt`. Never include `platform/<os>/` from outside `platform/`.
- `tests/` (`yp_add_test` in `tests/CMakeLists.txt`), `bench/` (corpus + external sampler), `scripts/`, `packaging/`, `i18n/`, `cmake/` (`YpTargetDefaults.cmake`, `Libmpv.cmake` → `Mpv::Mpv`).

Boundaries:
- `ui/` never includes `engine/` or libmpv/OpenGL headers; it talks to playback only through `IPlaybackEngine`. `app/main.cpp` creates `MpvEngine` and hands it to `MainWindow`, which owns it and destroys it before its child widgets.
- Every mpv command and property write is async; mpv's wakeup callback only queues one `drainEvents()` (atomic coalescing). `mpv_terminate_destroy` runs on a joined worker thread (ADR-011).
- Render path per OS:
  - **Windows (ADR-003):** `vo=gpu-next`, `gpu-api=d3d11`, mpv presents into `VideoWidget`'s native HWND via `wid` (`attachVideoOutput()`). Qt never paints there: no translucent child widgets over the video (overlays use mpv OSD or separate windows).
  - **macOS/Linux (ADR-022):** `vo=libmpv` + `mpv_render_context` (OpenGL) into `MpvGlWidget` (a `QOpenGLWidget`), returned by `IPlaybackEngine::createVideoWidget()` as a plain `QWidget`; `VideoWidget::setSurface()` makes it mouse-transparent and focus-less. All render calls on the GUI thread. `app/main.cpp` must call `MpvEngine::setDefaultSurfaceFormat()` (GL 4.1 core on macOS) **before** `QApplication`, or VideoToolbox falls back to copy-back. `main.cpp` also sets `LC_NUMERIC` to `C` after `QApplication` (mpv refuses to start otherwise).
- Window style (on-top, borderless) goes through `platform/WindowStyle.h`, never `QWidget::setWindowFlags` (it recreates the native window; ADR-015).

## Data locations (ADR-014)

`QStandardPaths::AppLocalDataLocation` (`app/main.cpp`): `%LOCALAPPDATA%\Y-Player`, `~/Library/Application Support/Y-Player`, `~/.local/share/Y-Player`. Holds `settings.ini`, `session.m3u8`, `resume.json`, `bookmarks.json`, `logs/y-player.log` (5 MB rotation, 3 kept). Screenshots go to `Pictures/Y-Player`. Nothing is uploaded. `--bench-report` runs never write these files.

## UI rules (ADR-023, ADR-024)

- **YBZ Design System** (repo `YBZ-Design-System`: `DESIGN.md`, `dist/css/tokens.css`, `dist/qt/ybz_tokens.py`, `docs/platforms/qt.md`). Black, white, greys; `#ff3b30` only for errors and destructive actions; no accents, gradients, shadows or glows.
- **Tokens:** `ui/YbzTokens.h` mirrors YBZ 1.0.0 by name and value (`--c-*` palette dark/light, spacing, radii, type, motion, icon stroke). Change a value in the design system first, then copy it here. Y-Player-only values are marked "extension" (increased-contrast palettes, track geometry).
- **Theme** (`ui/Theme.*`, `applyTheme(app, mode)`): Fusion + `QPalette` + one generated application stylesheet. Modes `dark`, `light`, `system` (labelled "Follow the system", "Follow Windows" on Windows), switched live. Windows high contrast keeps the native style and system colours (`nativeContrastActive()`); macOS/Linux increased contrast use pure black/white. Read colours from `currentPalette()` at paint time; never hard-code hex in widgets.
- **Roles, not inline styles:** set `ybzRole` on labels (`title|heading|label|field|help|status|time|count|error`), `ybzVariant` on buttons (`primary|danger`, one primary per context), `ybzInvalid` on line edits, or the object names listed in `Theme.h` (`ybzControlBar`, `ybzFooter`, …). Set them before the first show, or call `repolish(widget)` after changing one. Dialog button rows go through `dialogFooter()`.
- **Type:** the platform system font only (nothing bundled), tabular figures app-wide.
- **Icons:** outline SVGs in `ui/icons/` (24 grid, 1.5 stroke, round caps/joins), parsed by `ui/Icons.cpp` (no QtSvg) and tinted from the palette at paint time (`glyphIcon(Glyph, GlyphTone)`). A new icon needs a `Glyph` value and an entry in the `qt_add_resources` list in `ui/CMakeLists.txt`. No emoji, no icon fonts.
- **Motion:** ≤ 300 ms (`ybz::motion`: hover 150, focus/theme 200, dialog 250, layout 300). Use `motionMs()`, which returns 0 under `reducedMotion()`. QSS has no transitions: only `TrackSlider`/`SeekSlider` (track grows on hover/drag/focus) and the WelcomeView mark animate.
- **WelcomeView** fills the video area while nothing is loaded: mark, wordmark, tagline, dashed drop zone with the one primary *Open…* button, up to five recent files. Its light moves every 7 s (300 ms cross-fade), off when hidden or under reduced motion.
- **App icon:** `scripts/make_icon.py` is the single source: writes `app/resources/y-player.svg` (master), `y-player.png`, `y-player.ico`, `y-player.icns` (macOS only, `iconutil`), `y-player-macos.png` and `hicolor/` (16–512 + scalable). Needs `resvg-py` in a venv; outputs are committed. `ui/WelcomeView.cpp` draws the same mark from `kMark*` constants: change both together.
- Controls use `Qt::TabFocus` (ADR-019) so mouse clicks don't steal Space/arrows; all shortcuts are `QAction`s on the window, defined once in `playerActions()`.

## Packaging and releases (ADR-025)

Scripts in `packaging/` run locally and in `.github/workflows/release.yml`; output in `build/package/`: `windows/make-zip.ps1` (zip), `macos/make-dmg.sh` (+ `bundle_dylibs.py`, dmg), `linux/make-appimage.sh` (pinned linuxdeploy, AppImage). Details in `AGENTS.md`.
- A pushed tag `vX.Y.Z[-suffix]` publishes a GitHub Release; the tag **must equal** `project(VERSION)` (bump, commit, tag, push the tag). `gh workflow run release.yml --ref main` builds test artifacts only, never publishes. Release assets have fixed names (`Y-Player-Windows-x64.zip`, `Y-Player-macOS-arm64.dmg`, `Y-Player-Linux-x86_64.AppImage`) that the landing page links to via `releases/latest/download/`; never rename them.
- Unsigned: macOS is ad-hoc signed, not notarized; Windows SmartScreen asks once. Never `open` a built dmg/app while testing; smoke-run `Contents/MacOS/Y-Player --version` with `QT_QPA_PLATFORM=offscreen` and a temp `HOME`.

## Testing rules

- Headless only on the dev Mac: never show a window or steal focus. Don't use `./run.sh`, `./build-run.sh` or `scripts/build.sh … run` (they `open` the app) to verify; use ctest, offscreen runs, or the `--version` smoke run above.
- Never point tests or smoke runs at the real data dir (use a temp `HOME` / `QTemporaryDir`) or at the user's media. Use `tests/media/` (committed small clips, regenerated by `tests/media/generate.sh`, ADR-013). Playback stays muted.
- `tst_mpvengine` must skip, not fail, when the environment has no video output.

## Translations (ADR-019)

Every UI string goes through `tr()` / `QCoreApplication::translate`. `i18n/yplayer_fr.ts` is compiled by `qt_add_translations` (`app/CMakeLists.txt`) into `:/i18n`. After adding strings: `cmake --build --preset <preset> --target update_translations`, then `python3 i18n/fill_fr.py` (French text lives in its `FR` dict). Keep existing source strings byte-identical (the `.ts` keys on them); for a platform-specific wording, add a new string in the non-Windows branch instead of editing the Windows one.

## Conventions

- `QT_NO_KEYWORDS` everywhere: `Q_EMIT`, `Q_SIGNALS`, `Q_SLOTS`, never `emit`/`signals`/`slots`.
- Platform code uses `Q_OS_WIN` / `Q_OS_MACOS` (else Linux). A helper used on one platform only sits inside the same `#if`, or unused-function warnings break the other builds.
- Qt APIs newer than 6.9 need a `QT_VERSION_CHECK` guard (e.g. `platform/linux/WindowStyle.cpp`, 6.10 contrast hints).
- `.cmd`/`.bat` stay CRLF, `.sh` LF (`.gitattributes`). `.prettierrc.js` is for non-C++ files only.
- New source files must be added to their directory's `CMakeLists.txt`; new tests via `yp_add_test`.
