# macOS and Linux port: status

Y-Player builds and passes its unit tests on Windows, macOS and Linux (ADR-020, ADR-021). macOS and Linux
draw video through mpv's OpenGL render API (part B, ADR-022).

Commands for all three OSes are in `AGENTS.md`. The decisions are ADR-020 (toolchains, dependencies, CI)
and ADR-021 (platform layer) in `context/DECISIONS.md`.

## Part A: done

| Area | State |
|---|---|
| Compilers | MSVC (Windows, flags unchanged), AppleClang, GCC/Clang with `-Wall -Wextra -Werror` (`cmake/YpTargetDefaults.cmake`) |
| libmpv | Windows: `deps/mpv` + generated import lib, unchanged. macOS/Linux: pkg-config, else `find_library`, same `Mpv::Mpv` target (`cmake/Libmpv.cmake`) |
| Presets | `mac-debug`, `mac-release`, `linux-debug`, `linux-release` next to the unchanged Windows presets |
| Scripts | `build.sh`, `run.sh`, `build-run.sh`, `scripts/build.sh [debug\|release\|ci] [run] [exe]`. `scripts/fetch_deps.py` prints the package-manager steps off Windows |
| App | Windows `WIN32` + `.rc` + `windeployqt`. macOS `Y-Player.app` with `app/Info.plist.in` (bundle id, HiDPI, document types) and `y-player.icns`. Linux plain executable, with install rules for the binary, `y-player.desktop` and the hicolor icons |
| Platform layer | `platform/*.h` + `platform/{win,mac,linux}/` behind one target, `yp_platform` (see ADR-021 for the per-OS table) |
| Engine | hwdec choices per OS (`yp::hwdecValues()`, Settings dialog). `gpu-api=d3d11` and `osd-font=Segoe UI` only on Windows. `LC_NUMERIC=C` after `QApplication` on Unix. Off-thread teardown kept everywhere |
| Tests | Unit tests run with `QT_QPA_PLATFORM=offscreen`. Path fixtures differ per OS. `tst_mpvengine` skipped on macOS/Linux until part B; it now runs there (ADR-022) |
| CI | `.github/workflows/ci.yml`, one matrix job: `windows-2025` (unchanged steps), `macos-latest` (Homebrew), `ubuntu-24.04` (Qt 6.9.3 through aqtinstall, apt libmpv). Unit tests only on every OS (Windows sets `YP_SKIP_INTEGRATION=1`); the integration test runs locally only |

Verified locally on macOS only (Apple silicon, Homebrew Qt 6.12.1, mpv 0.42, offscreen). Linux, and
Windows after these changes, have **not been built anywhere yet**: the first CI run is their test. The
Cocoa window-style and LaunchServices code has never run under the real `cocoa` platform.

## Part B: video output on macOS/Linux (done, ADR-022)

mpv runs with `vo=libmpv` and draws through `mpv_render_context` (OpenGL) into a `QOpenGLWidget`.
Windows keeps `wid` + `gpu-next`/`d3d11` (ADR-003); none of the new code is built there.

| Piece | Where |
|---|---|
| Interface | `IPlaybackEngine::createVideoWidget(QWidget*)` (`core/PlaybackEngine.h`): non-null = the backend draws into that child widget; `nullptr` (Windows) = use `attachVideoOutput(nativeWindow)` |
| Renderer | `engine/mpv/MpvRenderContext.*`: one `mpv_render_context`, GUI thread only; mpv's update callback only queues `frameReady()`; X11/Wayland display handed to mpv on Linux |
| Widget | `engine/mpv/MpvGlWidget.*`: renderer created in `initializeGL()`, renders into `defaultFramebufferObject()` at device pixels with `flip_y`, `update()` on `frameReady()`, `report_swap` on `frameSwapped()`; freed on `aboutToBeDestroyed`/destruction |
| Engine | `kOptions`: `vo=libmpv`, `video-timing-offset=0`, `force-window=no`. `~MpvEngine` frees the renderer (GL context current) before `mpv_terminate_destroy`. `open()` before the first renderer is held and replayed |
| UI | `VideoWidget::setSurface()` hosts the engine's widget (mouse-transparent, no focus); `MainWindow` calls `createVideoWidget(video_)` off Windows |
| GL profile | `MpvEngine::setDefaultSurfaceFormat()` (4.1 core on macOS) must run before `QApplication`; with it hwdec is `videotoolbox` zero-copy, without it `videotoolbox-copy` (measured) |
| Test | `tst_mpvengine` runs on macOS (cocoa plugin, background-only process, no window) and Linux (skips without a GL context): offscreen FBO + the real widget unshown, pixel and orientation checks |

**Open:**

- ~~**`app/main.cpp` wiring**~~ done: `yp::mpv::MpvEngine::setDefaultSurfaceFormat()` runs before
  `QApplication` under `#ifndef Q_OS_WIN`.
- **Not verified in the real app:** on-screen drawing, resize, HiDPI, fullscreen (the ADR-019 overlay
  window), moving between screens, cursor auto-hide over the GL child. Only headless runs so far.
- **Linux:** never run. X11/GLX, Wayland and VA-API interop are untested; CI runs unit tests only.
- **Overlay:** with the render API Qt can draw over the video, so the fullscreen overlay window (ADR-019)
  could become a plain child widget on macOS/Linux.

## Still open (not part A or B)

- ~~**Look**~~ done (ADR-024): `ui/Theme.cpp` uses the system UI font per OS (Segoe UI only on
  Windows) and the `windows11` style only for Windows high contrast; `ui/Icons.cpp` paints the SVGs in
  `ui/icons/`, so control icons render on every OS. Still open: the default subtitle font is `Segoe UI`
  on every OS (`core/PlaybackEngine.h`, `SubtitleStyle`); libass falls back to a system font.
- ~~**Identity**~~ done (ADR-023): `y-player.icns` in the bundle, the qrc `branding` window icons
  (hicolor sizes, `y-player-macos.png` on macOS), hicolor install rules on Linux, `ui/WelcomeView`.
  Not yet checked: the `.ico` in Explorer and the icon in a real Linux desktop.
- **Packaging:** done for unsigned builds (ADR-025): `.github/workflows/release.yml` and `packaging/`
  produce a self-contained, ad-hoc signed `.dmg` (macdeployqt + `bundle_dylibs.py` for libmpv and its
  FFmpeg dylibs), an AppImage (linuxdeploy, with the installed `y-player.desktop` and hicolor icons) and
  a Windows zip. Still open: Developer ID signing and notarization, an x86_64 or universal macOS build,
  the dmg's minimum macOS (it inherits the Homebrew bottles' target, i.e. the runner's macOS), a Wayland
  platform plugin in the AppImage (xcb only today), and the "Open with" desktop entry written from inside
  an AppImage (it records the temporary mount path, not `$APPIMAGE`). The dmg was verified locally
  (otool scan, `codesign --verify --deep --strict`, `hdiutil verify`, offscreen smoke run); the AppImage
  and the zip have not been built anywhere yet: the first release workflow run is their test.
- **Info.plist types:** the document types rely on `public.movie`/`public.audio` plus imported UTIs for
  mkv, webm, flv, ogv, vob, ogg, opus and pls. They have not been checked with LaunchServices yet
  ("Open With" in the Finder, and `registerExtensions` from the bundle).
- **Shortcuts:** `Ctrl` maps to Command on macOS. Check `context/INIT.md` §12 for collisions with system
  shortcuts (for example `Ctrl+Space`).
- **Paths:** recent files, resume points and bookmarks compare paths case-insensitively on every OS.
  That is correct on Windows and default macOS volumes but merges `/a.mkv` and `/A.mkv` on Linux.
- ~~**Translations**~~ done: the macOS/Linux strings (hwdec labels, "Follow the system", the
  association help, the About text), the welcome screen and the playlist panel have French text
  (`update_translations`, then `i18n/fill_fr.py`).
- **Text that still says Windows:** the HDR passthrough hint ("Needs Windows HDR turned on for the
  display") still shows on every OS.
