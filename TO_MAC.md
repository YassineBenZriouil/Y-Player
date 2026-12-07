# macOS and Linux port: status

Y-Player builds and passes its unit tests on Windows, macOS and Linux (ADR-020, ADR-021). **macOS and
Linux have no video picture yet.** mpv runs there with `vo=null`, so playback, audio, seeking, tracks and
every property work, but nothing is drawn. Part B, below, adds the picture.

Commands for all three OSes are in `AGENTS.md`. The decisions are ADR-020 (toolchains, dependencies, CI)
and ADR-021 (platform layer) in `context/DECISIONS.md`.

## Part A: done

| Area | State |
|---|---|
| Compilers | MSVC (Windows, flags unchanged), AppleClang, GCC/Clang with `-Wall -Wextra -Werror` (`cmake/YpTargetDefaults.cmake`) |
| libmpv | Windows: `deps/mpv` + generated import lib, unchanged. macOS/Linux: pkg-config, else `find_library`, same `Mpv::Mpv` target (`cmake/Libmpv.cmake`) |
| Presets | `mac-debug`, `mac-release`, `linux-debug`, `linux-release` next to the unchanged Windows presets |
| Scripts | `build.sh`, `run.sh`, `build-run.sh`, `scripts/build.sh [debug\|release\|ci] [run] [exe]`. `scripts/fetch_deps.py` prints the package-manager steps off Windows |
| App | Windows `WIN32` + `.rc` + `windeployqt`. macOS `Y-Player.app` with `app/Info.plist.in` (bundle id, HiDPI, document types). Linux plain executable |
| Platform layer | `platform/*.h` + `platform/{win,mac,linux}/` behind one target, `yp_platform` (see ADR-021 for the per-OS table) |
| Engine | hwdec choices per OS (`yp::hwdecValues()`, Settings dialog). `gpu-api=d3d11` and `osd-font=Segoe UI` only on Windows. `LC_NUMERIC=C` after `QApplication` on Unix. Off-thread teardown kept everywhere |
| Tests | Unit tests run with `QT_QPA_PLATFORM=offscreen`. Path fixtures differ per OS. `tst_mpvengine` skips on macOS/Linux in `initTestCase`, before any window exists |
| CI | `.github/workflows/ci.yml`, one matrix job: `windows-2025` (unchanged steps), `macos-latest` (Homebrew), `ubuntu-24.04` (Qt 6.9.3 through aqtinstall, apt libmpv). Unit tests only off Windows |

Verified locally on macOS only (Apple silicon, Homebrew Qt 6.12.1, mpv 0.42, offscreen). Linux, and
Windows after these changes, have **not been built anywhere yet**: the first CI run is their test. The
Cocoa window-style and LaunchServices code has never run under the real `cocoa` platform.

## Part B: video output on macOS/Linux (not started)

The plan is the render API: `vo=libmpv` plus `mpv_render_context` with `MPV_RENDER_API_TYPE_OPENGL`,
drawing into a `QOpenGLWidget`. On macOS `--wid` embedding into an `NSView` is less supported, and on
Wayland it does not exist. Windows keeps `wid` + `gpu-next`/`d3d11` (ADR-003).

Hooks (the two in `MpvEngine.cpp` are marked `TODO(part B)` in the code):

- **`engine/mpv/MpvEngine.cpp`, `kOptions`:** the non-Windows `{"vo", "null"}` becomes `{"vo", "libmpv"}`.
  Keep `force-window=no`.
- **`engine/mpv/MpvEngine.cpp`, `MpvEngine::attachVideoOutput(quintptr)`:** the non-Windows branch only
  calls `mpv_initialize`. Part B creates the render context here, or in a new engine call made once the
  GL context exists. `mpv_render_context_free` must run before `mpv_terminate_destroy` in `~MpvEngine`,
  on the thread that owns the GL context.
- **`core/PlaybackEngine.h`, `IPlaybackEngine::attachVideoOutput(quintptr nativeWindow)`:** a native
  handle is not enough for the render API. Add a backend-neutral render hook to the interface, for example
  "render into the current GL FBO of size w×h" plus a "frame ready" signal, so `ui/` still never
  includes libmpv (ARCHITECTURE rules).
- **`ui/VideoWidget.{h,cpp}`:** on macOS/Linux this becomes a `QOpenGLWidget`, without
  `WA_NativeWindow`/`WA_PaintOnScreen`. `paintGL()` calls the engine's render hook, and mpv's update
  callback queues `update()` on the UI thread.
- **`ui/MainWindow.cpp`, constructor (`engine_->attachVideoOutput(... video_->winId())`):** switch to the
  new hook off Windows.
- **`tests/tst_mpvengine.cpp`, `initTestCase()`:** remove the non-Windows `QSKIP`. The portable
  `handleCount()`/`threadCount()` helpers are already in place. The COM check stays Windows-only.
- **ADR-003 consequences:** with the render API Qt can draw over the video, so the fullscreen overlay
  window (ADR-019) could become a plain child widget on macOS/Linux. Write an ADR when part B lands.

## Still open (not part A or B)

- **Look:** `ui/Theme.cpp` picks Segoe UI fonts and the `windows11` style in high-contrast mode.
  `ui/Icons.cpp` uses the Segoe icon fonts, so control icons are blank on macOS/Linux. The restyle work
  owns both files. The default subtitle font is `Segoe UI` (`core/PlaybackEngine.h`, `SubtitleStyle`);
  libass falls back to a system font.
- **Packaging:** `.icns` (extend `scripts/make_icon.py`), `macdeployqt` plus bundling `libmpv` and its
  FFmpeg dylibs, code signing and notarization. On Linux, an AppImage or Flatpak and an installed
  `.desktop` file (today the file is written only when the user applies file associations).
- **Info.plist types:** the document types rely on `public.movie`/`public.audio` plus imported UTIs for
  mkv, webm, flv, ogv, vob, ogg, opus and pls. They have not been checked with LaunchServices yet
  ("Open With" in the Finder, and `registerExtensions` from the bundle).
- **Shortcuts:** `Ctrl` maps to Command on macOS. Check `context/INIT.md` §12 for collisions with system
  shortcuts (for example `Ctrl+Space`).
- **Paths:** recent files, resume points and bookmarks compare paths case-insensitively on every OS.
  That is correct on Windows and default macOS volumes but merges `/a.mkv` and `/A.mkv` on Linux.
- **Translations:** the new macOS/Linux strings (hwdec labels, "Follow the system", the association help)
  have no French text yet. Run `update_translations` and `i18n/fill_fr.py`.
- **Text that still says Windows:** some settings descriptions (for example the HDR passthrough hint)
  still mention Windows on every OS.
