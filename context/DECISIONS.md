# Architecture Decision Records

Each ADR records the context, the decision, and the evidence behind it. Revisit an ADR when its evidence changes; do not silently drift from it.

---

## ADR-001 — Media engine: libmpv

**Status:** Accepted (2026-10-11)

**Context:** The engine needs broad codec and container support, hardware decoding (D3D11VA), a high-quality renderer, subtitles (libass), and A/V sync, without rewriting a media stack.

**Options**
- **libmpv**: a mature player core on top of FFmpeg. It includes the gpu-next renderer (libplacebo), libass, hwdec selection and fallback, a property/command API, and an event loop.
- **Custom FFmpeg pipeline**: full control, but we would have to reimplement A/V sync, the renderer, subtitles, hwdec interop, and frame scheduling. That is months of work just to reach parity, with high risk.

**Decision:** Use libmpv (client API 2.5, mpv `v0.41.0-1122-gaccb7b282`, shinchiro Windows build). The app talks to it only through an `IPlaybackEngine` interface (Phase 1), so another backend stays possible.

**Evidence:** The spike (`spikes/mpv-embed/`) plays a local MP4 with video and audio inside a Qt window on this machine, as confirmed by the owner. It also plays a synthetic 1080p60 source in both embed modes (ADR-003).

**Revisit if:** Phase 3/4 benchmarks show an mpv bottleneck that cannot be fixed through configuration.

---

## ADR-002 — UI framework: Qt 6 Widgets (6.9.3)

**Status:** Accepted

**Context:** We need a native, low-overhead desktop UI with menus, settings dialogs, shortcuts, DPI scaling, accessibility, and i18n.

**Options**
- **Qt 6 Widgets**: mature, native-feeling, low overhead, and provides `winId()` for embedding. LGPL.
- **Qt Quick/QML**: smoother animations, but heavier, with a scene graph competing for the GPU. Embedding a native swapchain is more awkward.
- **Raw Win32 / WinUI 3**: Win32 is very costly for settings UIs. WinUI 3 has a large runtime and makes embedding a native child swapchain awkward.

**Decision:** Use Qt 6 Widgets with the MSVC build.

**Why 6.9.3 and not 6.11/6.12:** `aqtinstall` 3.3.0 (the latest on PyPI) cannot read the repository layout Qt uses from 6.10 onward. 6.9.3 installs headlessly without a Qt account. Moving to a newer Qt (through the official installer or a fixed aqt) is a Phase 1+ task and does not affect the architecture.

---

## ADR-003 — Render path: native child window (`wid`) + `vo=gpu-next`, `gpu-api=d3d11`

**Status:** Accepted

**Context:** `Init.md` §5.2–5.3 asks for D3D11 presentation, zero-copy hardware frames, and display-synced timing.

**Finding (verified in `third_party/mpv/include/mpv/render.h`):** The libmpv render API supports only **OpenGL** and **software** rendering. It has no D3D11 option. So:
- **Render API (`vo=libmpv`) + QOpenGLWidget**: mpv draws into a Qt OpenGL FBO, and Qt composites it. That means OpenGL on Windows (D3D11VA frames need a WGL/DX interop hop), an extra composition copy, and Qt's paint loop in the timing path.
- **`wid` embedding**: mpv owns a D3D11 swapchain on a native child window. It uses d3d11va surfaces directly (the zero-copy path), plus mpv's own display-sync and frame timing.

**Spike measurements** (`spikes/mpv-embed/results.jsonl`). Setup: synthetic `testsrc2` 1080p60 clips encoded with FFmpeg, 15 s measured after a 3 s warm-up, a 1280×720 window, one sample per cell, on a Ryzen 5 5500 + RTX 3050 + 1080p 180 Hz display. CPU is % of one core.

| Clip | Mode | hwdec active | CPU | VO drops | Working set | Private | Time to first frame |
|------|------|-------------|-----|----------|-------------|---------|------|
| H.264 8-bit | `wid` | d3d11va | **6.1 %** | 0 | 157 MB | 200 MB | 414 ms |
| H.264 8-bit | `wid` | no (SW) | 35.0 % | 0 | 220 MB | 273 MB | 407 ms |
| H.264 8-bit | `gl` | nvdec | 21.5 % | 2 | 242 MB | 682 MB | 96 ms |
| HEVC 10-bit | `wid` | d3d11va | **7.1 %** | 0 | 147 MB | 200 MB | 450 ms |
| HEVC 10-bit | `wid` | no (SW) | 47.6 % | 0 | 293 MB | 352 MB | 442 ms |
| AV1 10-bit | `wid` | d3d11va | **9.6 %** | 0 | 145 MB | 183 MB | 476 ms |
| AV1 10-bit | `wid` | no (SW) | 41.9 % | 0 | 279 MB | 357 MB | 421 ms |
| AV1 10-bit | `gl` | nvdec | 16.1 % | 5 | 273 MB | 1010 MB | 176 ms |
| AV1 10-bit | `gl` | no (SW) | 54.9 % | 4 | 421 MB | 667 MB | 122 ms |

The owner stopped the run partway through, so the VP9 and 4K rows and some `gl` cells were never measured. The owner also confirmed separately that a real MP4 plays with picture and sound.

**Reading:** `wid` with d3d11va uses about 2–3× less CPU, has 0 dropped frames versus 2–5 for `gl`, and has 3–5× less private memory. With `gl`, mpv falls back to nvdec + GL interop rather than d3d11va, which confirms the extra hop. `gl` reaches its first frame faster (100–180 ms versus 400–480 ms for `wid`). The cost on the `wid` side is most likely D3D11 device and swapchain creation per window, and Phase 3 should investigate it (for example by reusing the swapchain across files). These are single samples and only show direction; real benchmarks are Phase 3.

**Decision:** Use `wid` embedding with `vo=gpu-next`, `gpu-api=d3d11`, and `hwdec=auto-safe`.

**Consequences**
- **Airspace:** Qt widgets cannot be drawn semi-transparently on top of the mpv child window. Overlays (seek bar, OSD) must be one of:
  (a) mpv's own OSD/overlay commands,
  (b) separate layered top-level windows that track the video, or
  (c) opaque docked controls.
  Phase 2 uses opaque controls and mpv OSD. Phase 7 evaluates (b).
- Phase 3 must check the cause of the slower time to first frame.

---

## ADR-004 — Toolchain & build: MSVC (VS 2026 Build Tools) + CMake + Ninja, prebuilt dependencies

**Status:** Superseded by ADR-020 (it still describes the Windows toolchain, which is unchanged; the "MSVC only" rule is gone)

**Decision**
- **Compiler:** MSVC 19.51 (toolset 14.51, VS 2026 Build Tools), C++20, `/W4 /permissive-`. It is ABI-compatible with the Qt `msvc2022_64` binaries (the spike links and runs).
- **Build:** CMake 4.3 (bundled with Build Tools) and Ninja 1.13.
- **Dependencies:** prebuilt binaries, not vcpkg/Conan:
  - Qt comes from the official repository via aqtinstall.
  - libmpv comes from shinchiro's `mpv-winbuild-cmake` releases.
  - Building Qt and mpv/FFmpeg from source through vcpkg takes hours and adds no value for now.
- **libmpv import library:** the package ships a MinGW `.dll.a`. CMake generates an MSVC `mpv.lib` from the DLL's exports (`dumpbin` + `lib /def`).
- **x64 only for now.** ARM64 is post-1.0 (`context/PHASES.md`).

**Phase 1 follow-up:** a fetch script with pinned versions and SHA-256 checks instead of manual downloads.

---

## ADR-005 — Product license: GPL-3.0-or-later

**Status:** Accepted as default. **Needs owner confirmation** before any public or commercial distribution.

**Context:** The libmpv build we use is GPL. Its configuration does not set `-Dgpl=false`, and mpv's `gpl` option defaults to `true`. FFmpeg inside it is also a GPL build. Qt is LGPL-3.0.

**Decision:** License Y-Player under GPL-3.0-or-later. That is compatible with all current dependencies.

**Alternative:** if closed-source distribution is needed later, self-build an LGPL libmpv/FFmpeg. That costs some GPL-only filters and encoders. See [`LICENSES.md`](LICENSES.md).

---

## ADR-006 — Security defaults for the embedded engine

**Status:** Accepted

**Context:** The libmpv build includes Lua and JavaScript scripting, libarchive, and user-config loading. Media files are untrusted input (`Init.md` §17).

**Decision:** The product always sets `config=no` and `load-scripts=no`. It never passes user-controlled strings into mpv commands that run shell or scripts. Archive and URL protocol handling stays limited to local files until network playback is designed. The spike already uses `config=no`.

---

## ADR-007 — Product identity

**Status:** Accepted (direction; final assets in Phase 7)

- **Name:** **Y-Player** (the project's working name, unrelated to PotPlayer branding).
- **Visual direction:** dark-first neutral UI (near-black #0E0F12 background, #E6E8EC text) with a single accent (electric teal #19C3B4), and an optional light theme. Thin, precise typography (Segoe UI Variable, the system font, with nothing to bundle).
- **Icon:** placeholder: a stylized "Y" fused with a play triangle. Final icon in Phase 7.

---

## ADR-008 — Unit tests: Qt Test + CTest

**Status:** Accepted (Phase 1)

**Context:** `PHASES.md` suggested GoogleTest or Catch2.

**Decision:** Use Qt Test, which ships with qtbase (already a dependency). It runs through CTest (`ctest --preset <name>`), and each test is one executable, `tests/tst_<area>.cpp`. This adds no dependency or download, and it handles Qt types and event loops natively. GoogleTest's main advantages, parameterized and death tests, are not needed yet.

---

## ADR-009 — Logging: Qt message handler + rotating file

**Status:** Accepted (Phase 1)

**Decision:** Do not add a logging library (spdlog etc.). `core/Logging.*` installs a Qt message handler, so all Qt-internal and Y-Player logging goes through one path. It writes to a size-rotated file in `%LOCALAPPDATA%\Y-Player\logs`. Categories (`yp.<module>`) give per-module filtering through `QT_LOGGING_RULES`. Each record is flushed as it is written, so the last lines survive a crash. Logging volume during playback must stay low (`INIT.md` §5.6). The flush cost is acceptable at that volume and gets measured in Phase 3.

---

## ADR-010 — Dependencies: pinned fetch script into `deps/`

**Status:** Accepted (Phase 1). This replaces the manual steps from Phase 0.

**Decision:** `scripts/fetch_deps.py` installs the following into the gitignored `deps/`:
- **Qt 6.9.3**, `qtbase` only. It is installed through aqtinstall 3.3.0 in a local venv, and aqt verifies Qt's checksums.
- **libmpv**, a pinned release URL plus a SHA-256 check.

The script is idempotent: stamp files skip work that is already done, and a partial Qt install is never mistaken for a complete one. Qt downloads run one at a time with retries, because download.qt.io drops TLS connections under parallel load (seen twice).

`scripts\build.cmd [preset] [run]` is the single entry point used locally and in CI:

1. find MSVC
2. fetch dependencies
3. configure
4. build
5. run the tests

**Static analysis:** clang-tidy (LLVM 23.1.3) runs in the `ci` preset with warnings as errors (`.clang-tidy`). The MSVC `/W4 /WX` setting applies to every preset.

---

## ADR-011 — Run libmpv teardown off the UI thread (unmatched `CoUninitialize`)

**Status:** Accepted (Phase 2). Revised in Phase 5.

**Context:**
- Closing the app after using fullscreen crashed in about 1 of 3 runs with an access violation in `~QApplication`. The symbolized stack was `QWindowsContext::~QWindowsContext` → `winrt::clear_factory_cache` → a call into the already-unloaded `C:\Windows\System32\Windows.UI.dll`.
- A probe showed the UI thread's COM apartment present before `mpv_terminate_destroy` (`CoInitializeEx` returned `S_FALSE`) and **gone** after it (`S_OK`). libmpv's teardown calls `CoUninitialize` on its calling thread without matching it. That tears down Qt's OLE apartment, which unloads the WinRT DLL whose factory Qt cached (for example when entering fullscreen).

**First fix, Phase 2:** hold one extra COM reference on the UI thread.
- This passed the Phase 2 tests.
- In Phase 5 it **failed**: with more engine lifecycles and features in play, the apartment was still destroyed, and the test process crashed in `~QApplication` the same way. A single reference can't absorb an unknown number of stray calls.

**Decision:** `~MpvEngine` runs `mpv_terminate_destroy` on a throwaway `std::thread` and joins it. mpv's stray `CoUninitialize` hits a thread with no COM state, where it does nothing. Teardown stays synchronous, so the video window still outlives mpv. The extra-reference workaround is removed.

**Evidence:**
- `tst_mpvengine`: 23 of 23 pass, including `teardownIsFastAndKeepsComApartment` (UI-thread COM intact after teardown; teardown took 63 ms). The process exits cleanly after 20+ engine lifecycles.
- Before the change, the same test run failed that check and crashed on exit.

**Revisit:** report upstream to mpv.

---

## ADR-012 — Benchmark method: external sampler + in-process report

**Status:** Accepted (Phase 3)

**Context:** PotPlayer exposes no internals, and comparisons must use identical methods (`INIT.md` §6).

**Decision:**
- **External metrics, the same for every player** (`bench/run_bench.py`):
  - CPU as process CPU time over wall time
  - working set and private bytes
  - per-process GPU engine utilisation, split by engine type (3D, VideoDecode, VideoProcessing, Copy)
  - GPU dedicated and shared memory, via Windows PDH counters
  - time from launch to window shown
  - same window size (1280×760), same warm-up and sampling period, players interleaved per clip to spread thermal drift
- **Y-Player-only metrics** come from `--bench-report`: startup, first frame, frame drops, A/V offset, seek latency.
- **Audio** is muted at the default device endpoint for the run and then restored, so both players keep a real audio pipeline while the user hears nothing.
- **Corpus:** synthetic clips from `bench/make_corpus.py`, recorded with SHA-256 hashes in `bench/corpus-manifest.json`. The media itself is not committed.

**Limits:**
- "First frame" is mpv's `playback-restart` (the first frame is ready to present), not a photon measurement.
- Audio underruns are not exposed by libmpv and are not measured.
- PotPlayer's first-frame and seek times can't be observed from outside.

---

## ADR-013 — Small test clips are committed

**Status:** Accepted (Phase 2)

`tests/media/` holds four 3-second 320×240 clips (H.264/AAC MP4, HEVC 10-bit/AAC MKV, VP9/Opus WebM, AV1 10-bit/Opus MKV), about 350 KB in total, plus a fake media file. They're committed so the integration test runs on a fresh clone and in CI, with no download. `tests/media/generate.sh` regenerates them.

---

## ADR-014 — Local persistence: one INI, a session playlist, a resume file

**Status:** Accepted (Phase 5)

**Decision:** Everything Y-Player stores lives in `%LOCALAPPDATA%\Y-Player` (`INIT.md` §17: local only, never uploaded):
- `settings.ini` (`QSettings` INI): volume, mute, audio channels, resume on/off, repeat and shuffle, recent files, subtitle style, shortcut overrides (only bindings that differ from the defaults), always-on-top, current playlist index.
- `session.m3u8`: the playlist, restored on start without autoplay.
- `resume.json`: stop positions keyed by path. Policy: media shorter than 60 s, stops before 10 s and stops in the last 20 s are not kept, and at most 500 entries are stored, evicting the least recently used.
- `logs/`: see ADR-009.

These files are saved on close and when the shortcut or subtitle-style dialogs are accepted. `--bench-report` runs never write them, so benchmarks can't resume old positions or overwrite the user's session.

Phase 6's settings window will edit the same keys, so no migration is needed.

---

## ADR-015 — Window style changes go through Win32, not Qt window flags

**Status:** Accepted (Phase 5)

**Context:** `QWidget::setWindowFlags` (for `WindowStaysOnTopHint`, `FramelessWindowHint`) recreates the top-level native window, and with it the native video child window that libmpv presents into.

**Decision:** Always-on-top uses `SetWindowPos(HWND_TOPMOST)`. Borderless removes `WS_CAPTION` with `SetWindowLongPtr`, keeping the resizable frame (`platform/win/WindowStyle`). In borderless mode a drag on the video moves the window (`QWindow::startSystemMove` after the drag distance, so double-click still toggles fullscreen). Leaving fullscreen re-applies borderless, because Qt restores the caption.

**macOS/Linux (ADR-021):** the same rule holds; macOS changes the `NSWindow` level and style mask directly, Linux uses `QWindow::setFlags` on the existing window (which, unlike `QWidget::setWindowFlags`, does not recreate it).

---

## ADR-016 — Settings model: one validated struct, applied to the engine as a diff

**Status:** Accepted (Phase 6)

**Decision:**
- `core/EngineSettings` holds everything the backend applies: hardware decoding, scaler, HDR, smooth motion, picture, filters, equalizer, normalization, languages, cache, threads, log level. It uses backend-neutral values.
- `core/PlayerSettings` adds UI preferences: resume, session restore, autoplay, seek steps, exact seek, always-on-top, subtitle style, channels, volume.
- **Loading validates:** unknown choices fall back to defaults, numbers are clamped, language lists are restricted to letters, and colours must be `#RRGGBB`. So a hand-edited or imported file can never push arbitrary strings into mpv options.
- `IPlaybackEngine::applySettings()` sends only what changed since the last call. Filter chains (`vf`, `af`, shaders) are only rebuilt when their resulting string changes, so an unrelated change causes no playback glitch.

**Filter costs, shown in the UI next to each option:**
- **No measurable cost:** picture controls (renderer).
- **Small GPU cost:** sharpen (a luma unsharp-mask shader, written to `%TEMP%` and tuned through `glsl-shader-opts`, so strength changes don't reload it).
- **GPU cost per frame or refresh:** EWA scaler, smooth motion.
- **CPU filter:** denoise (`hqdn3d`), which forces a GPU→CPU copy per frame with hardware decoding. Flip is also a CPU filter; flip and denoise share one `vf` chain.
- **Negligible CPU:** equalizer (10 × FFmpeg `equalizer`) and `dynaudnorm`.

**Profiles:**
- Built-in profiles are Balanced, High quality and Power saver.
- User profiles are stored as `profiles/<percent-encoded name>/…` in `settings.ini`.
- A profile is an `EngineSettings` snapshot.

**Export/import:**
- Exported: only portable groups (engine, subtitles, audio, playback, window, shortcuts, profiles).
- Never exported: recent files, the playlist, resume points.

**Bookmarks:** stored in `bookmarks.json`, per file.

---

## ADR-017 — File associations: per-user "Open with", the user picks the default

**Status:** Accepted (Phase 6)

**Decision:**
- Under `HKCU\Software\Classes`, register the ProgID `YPlayer.Media` (open command and icon), and add `.ext\OpenWithProgids\YPlayer.Media` for each checked type. No admin rights are needed. Unchecking removes the entry, and the ProgID is removed with the last one.
- Windows 10/11 block programs from setting themselves as the default (UserChoice is hash-protected), so the page offers a button that opens Settings › Default apps instead of trying to bypass that.

---

## ADR-018 — Visual identity and theming

**Status:** Accepted (Phase 7). Finalizes ADR-007.

**Decision:**
- **Icon:** a white "Y" monogram on a teal (#23D3C3 → #12A99C) rounded square. It is generated by `scripts/make_icon.py` (pure Python) into `app/resources/y-player.ico` (16–256 px, for the exe resource) and `y-player.png` (the window icon). It is original: no PotPlayer or third-party art.
- **Theme:**
  - Qt's Fusion style with brand palettes. Dark is #0E0F12/#17191E with #E6E8EC text. Light is #F3F4F6 with #16181C text.
  - The accent is teal: #19C3B4 on dark, and a darker #0E8F84 on light so white text on it stays readable.
  - "Follow Windows" tracks `QStyleHints::colorScheme` live.
  - The only stylesheet is for the slider groove and handle, with a focus border.
- **High contrast:** when Windows contrast themes are on, the native style and system palette are used untouched. Accessibility beats branding.
- **Font:** Segoe UI Variable Text on Windows 11, Segoe UI otherwise. Both ship with Windows, so nothing is bundled.
- **Control icons:** Segoe Fluent Icons or Segoe MDL2 glyphs in palette colours, re-created on every theme change.
- **On-screen messages:** mpv OSD with #E6E8EC text, a #0E0F12 outline and size 30.

---

## ADR-019 — Fullscreen controls, keyboard focus, translations

**Status:** Accepted (Phase 7)

**Fullscreen controls:**
- A Qt child widget can't be drawn over the native mpv window (ADR-003). So in fullscreen the control bar is moved into a frameless `Qt::Tool` window owned by the main window. It's flagged `WindowDoesNotAcceptFocus`, so clicking it never takes keyboard focus from the main window's shortcuts.
- Mouse movement over the video (mouse tracking on `VideoWidget`) shows it. A 2.5 s timer hides it along with the cursor, except while the bar is hovered or the seek bar is being dragged.

**Keyboard focus:**
- Controls use `Qt::TabFocus`: reachable with Tab for keyboard and screen-reader users, while a mouse click doesn't take focus, so Space and the arrows keep driving playback.
- The focused seek bar handles Left/Right, Home and End itself.

**Seek preview:** a time tooltip (plus the chapter name) on hover. Frame thumbnails are deferred: they need a second decoder instance, and `INIT.md` §11 only wants previews "if implemented efficiently".

**Translations:**
- Every UI string goes through `tr()` or `QCoreApplication::translate`.
- `qt_add_translations` compiles `i18n/*.ts` into `.qm` files embedded at `:/i18n`.
- French is the proof language: all 399 strings are translated, maintained by `i18n/fill_fr.py`.
- The language comes from Settings › General (System, English, Français) and applies at start.
- Qt's own built-in dialog texts (standard buttons, file dialogs) stay English until `qttranslations` is added.

**Dependency:** `qttools` (lupdate/lrelease) is added to `scripts/fetch_deps.py`. It's a build tool and isn't shipped.

---

## ADR-020 — Three platforms: MSVC on Windows, AppleClang on macOS, GCC/Clang on Linux

**Status:** Accepted (supersedes ADR-004's "MSVC only")

**Context:** Y-Player was Windows + MSVC only: `CMakeLists.txt` refused any other compiler and the dependency script refused any other OS. The product should also build and be tested on macOS and Linux. Part A of the port (this ADR) is build system, platform layer and CI; part B is video output on macOS/Linux (`TO_MAC.md`).

**Decision**
- **Compilers:** MSVC on Windows (unchanged flags: `/W4 /WX /permissive- /utf-8 /Zc:__cplusplus` and the Win32 defines). AppleClang on macOS, GCC or Clang on Linux, with `-Wall -Wextra -Werror` and no Win32 defines (`cmake/YpTargetDefaults.cmake`). `QT_NO_KEYWORDS` everywhere. clang-tidy (`.clang-tidy`, warnings as errors) stays a Windows CI gate.
- **Dependencies:** Windows keeps the pinned fetch into `deps/` (ADR-010). macOS and Linux use the system package manager: Homebrew `qt mpv ninja pkgconf`; on Linux the distribution's `libmpv-dev` and a Qt ≥ 6.9 (apt where the distribution has it, otherwise aqtinstall with the same 6.9.3 pin as Windows). `cmake/Libmpv.cmake` finds libmpv through pkg-config, falling back to `find_library`, and exposes the same `Mpv::Mpv` target. `scripts/fetch_deps.py` prints these instructions on macOS/Linux and exits 0.
- **Qt versions:** code must build against Qt 6.9.3 (the Windows pin) and the current Homebrew Qt (6.12 at the time of writing). APIs newer than 6.9 are guarded with `QT_VERSION_CHECK`.
- **Presets and scripts:** `mac-debug`/`mac-release` and `linux-debug`/`linux-release` (Ninja, conditioned on the host) next to the unchanged Windows presets. `scripts/build.sh` and the root `build.sh`/`run.sh`/`build-run.sh` mirror the `.cmd` scripts (`.sh` names, because a root `build` file would clash with the `build/` directory).
- **App packaging in the build tree:** Windows keeps `WIN32` + `y-player.rc` + `windeployqt`. macOS builds `Y-Player.app` (`MACOSX_BUNDLE`, `app/Info.plist.in`: bundle id `com.ybz.yplayer`, `NSHighResolutionCapable`, `CFBundleDocumentTypes` for the video/audio/playlist types). Release packaging (`macdeployqt`, bundling libmpv, `.icns`, signing, AppImage) is separate work.
- **Unix runtime details:** `main.cpp` sets `LC_NUMERIC` to `C` after `QApplication` (mpv refuses to start otherwise). Unit tests run with `QT_QPA_PLATFORM=offscreen` (set by `tests/CMakeLists.txt`). Hardware-decoding choices are per platform (`yp::hwdecValues()`: d3d11va on Windows, videotoolbox on macOS, vaapi/nvdec on Linux). `gpu-api=d3d11` and `osd-font=Segoe UI` are Windows-only. Path fixtures in the unit tests are per platform; path comparisons stay case-insensitive everywhere for now.
- **Until part B:** macOS/Linux run mpv with `vo=null` and `force-window=no`: playback, audio and all properties work, no picture is drawn, and mpv never opens a window of its own. `tst_mpvengine` (label `integration`) skips there.
- **CI:** one `build` job with an OS matrix (`fail-fast: false`): `windows-2025` (unchanged steps, `scripts\build.cmd ci`), `macos-latest` (arm64, Homebrew) and `ubuntu-24.04` (apt Qt is 6.4, so Qt 6.9.3 via aqtinstall `linux_gcc_64`). macOS/Linux run `scripts/build.sh ci` (Release + unit tests).
- **Verification at the time of writing:** macOS was built and tested locally. Linux, and Windows after these changes, have not been built anywhere yet; their first CI run is the test.

---

## ADR-021 — Platform layer: neutral headers, one target, one implementation per OS

**Status:** Accepted

**Context:** `ui/`, `app/` and `tests/` included `platform/win/*.h` directly and linked `yp_platform_win`, so nothing could build off Windows.

**Decision**
- The headers live in `platform/` (`SystemInfo.h`, `WindowStyle.h`, `FileAssociations.h`) and declare one API in `yp::platform`. Callers include only these.
- One CMake target, `yp_platform`, compiles `platform/win/*.cpp`, `platform/mac/*.mm` (Objective-C++, ARC) or `platform/linux/*.cpp` by platform. Code shared by all of them (the associable extension list) is in `platform/FileAssociations.cpp`.
- Window handles stay `quintptr` (`WId` is `quintptr` on every Qt 6 platform; on macOS it holds an `NSView*`).

| Function | Windows | macOS | Linux |
|---|---|---|---|
| `querySystemInfo` CPU | registry `ProcessorNameString` | `sysctl machdep.cpu.brand_string` | `/proc/cpuinfo` (`model name`/`Hardware`/`Model`), else the architecture |
| `querySystemInfo` GPUs | DXGI adapters | `MTLCopyAllDevices` (dedicated memory only for non-unified GPUs) | `/sys/class/drm/card*`: vendor + driver + PCI id, best effort (no marketing names without pci.ids) |
| `processAgeMs` | `GetProcessTimes` | `proc_pidinfo(PROC_PIDTBSDINFO)` | `/proc/self/stat` start time vs `CLOCK_BOOTTIME` (10 ms resolution) |
| `setAlwaysOnTop` | `SetWindowPos(HWND_TOPMOST)` | `NSWindow.level` floating/normal | `QWindow::setFlag(WindowStaysOnTopHint)` (X11; Wayland compositors ignore it) |
| `setBorderless` | remove `WS_CAPTION` | remove `NSWindowStyleMaskTitled`, keep resizable | `QWindow::setFlag(FramelessWindowHint)` (the WM's resize border goes too) |
| `highContrastEnabled` | `SPI_GETHIGHCONTRAST` | `accessibilityDisplayShouldIncreaseContrast` | Qt ≥ 6.10 `QAccessibilityHints::contrastPreference`, else false |
| File associations | HKCU `OpenWithProgids` + Default apps page | Info.plist "Open With"; register = LaunchServices default viewer; unregister = no-op (macOS cannot hand a type back) | `y-player.desktop` in `$XDG_DATA_HOME/applications` + `xdg-mime default`; unregister edits `mimeapps.list` |
| `hasDefaultAppsSettings` | true | false (button hidden) | false (button hidden) |

- The mac window functions do nothing unless the QPA platform is `cocoa`: under `offscreen` (tests, headless runs) `winId()` is not an `NSView*`.
- The Linux window functions change the `QWindow`'s flags but not the `QWidget`'s copy, so a later `QWidget::setWindowFlags` would drop them. `MainWindow` never calls it (ADR-015).

---

## ADR-022 — macOS/Linux video: mpv's OpenGL render API in a QOpenGLWidget

**Status:** Accepted (part B of the port; ADR-003 still holds on Windows)

**Context:** ADR-003 embeds mpv's own window (`--wid`) and presents with D3D11. On macOS `--wid` into an `NSView` is poorly supported, and Wayland has no foreign-window embedding at all. Until now macOS/Linux ran `vo=null` (ADR-020): no picture.

**Decision**
- **Output:** on macOS/Linux mpv runs with `vo=libmpv` and draws through `mpv_render_context` with `MPV_RENDER_API_TYPE_OPENGL`. `force-window=no` stays (mpv never opens a window of its own). `video-timing-offset=0` so `mpv_render_context_render()` on the GUI thread never blocks until a frame's display time. Windows keeps `wid` + `gpu-next`/`d3d11`; none of the new code is compiled there.
- **Interface:** `IPlaybackEngine::createVideoWidget(QWidget* parent)` (default `nullptr`). A backend that draws itself returns a child widget; the UI lays it out and never paints it. `nullptr` means "give me a native window" through `attachVideoOutput()` (Windows). `ui/` still never sees libmpv or OpenGL code: `VideoWidget::setSurface()` puts the returned widget in a zero-margin layout, marks it `WA_TransparentForMouseEvents` and `Qt::NoFocus`, so double-click, context menu, drag and cursor auto-hide stay on `VideoWidget`.
- **Classes (`engine/mpv`, non-Windows only):** `MpvRenderContext` (QObject) wraps one `mpv_render_context`: creation with `QOpenGLContext::getProcAddress`, `render(fbo, device-pixel size, flipY)`, `reportSwap()`, `frameReady()` signal. `MpvGlWidget` (QOpenGLWidget) asks the engine for a renderer in `initializeGL()`, renders into `defaultFramebufferObject()` at `size() × devicePixelRatioF()` with `flip_y`, calls `update()` on `frameReady()` and `reportSwap()` on `frameSwapped()`. With no renderer it clears to black.
- **Threading:** all render calls run on the GUI thread with the widget's context current. mpv's update callback (an mpv thread) does nothing but queue one `frameReady()` onto the GUI thread, coalesced by an atomic flag. Clearing the callback (`mpv_render_context_set_update_callback(nullptr)`) synchronises with a callback in progress; queued signals die with the QObject.
- **Lifetimes:** the engine owns the renderer (one per mpv core). Whichever goes first frees it, with its GL context current: `~MpvEngine` (before `mpv_terminate_destroy`, making the widget's context current through a callback; this is `MainWindow`'s order, its engine member dies before its child widgets), `~MpvGlWidget`, or the context's `aboutToBeDestroyed` (the widget moves to another top-level window, Qt recreates the context and `initializeGL()` makes a new renderer). Both sides hold `QPointer`s. Freeing the renderer while a file plays makes mpv deselect the video track; the engine remembers it and selects it again on the next renderer.
- **Startup order:** `mpv_initialize` runs in `createVideoWidget()`, but the GL context only exists at the first show. mpv cannot start video without a renderer (it would disable the video track), so `open()` before the first renderer attempt is held and replayed by `createRenderContext()`; `stop()` drops it. After a failed attempt files open without video and `errorOccurred()` has been emitted.
- **Surface format (macOS):** `MpvEngine::setDefaultSurfaceFormat()`, called before `QApplication`, makes the process default an OpenGL 4.1 core profile. It must be the default, not just the widget's format: the widget's context is shared with the window's compositing context, and macOS cannot share across profiles. Linux keeps the driver's default context.
- **Hardware decoding:** `hwdec=auto-safe` stays. Measured on Apple silicon (mpv 0.42, Qt 6.12) with `tst_mpvengine`: with the 4.1 core context mpv uses **`videotoolbox`** (zero-copy IOSurface → GL rectangle-texture interop) for H.264, HEVC 10-bit, VP9 and AV1. With Apple's default 2.1 legacy context it logs "libmpv_render/videotoolbox need >= OpenGL 3.0 for core rectangle texture support" and falls back to **`videotoolbox-copy`** (frames copied back to system memory), so zero-copy depends on the surface format above; `MpvRenderContext` warns if it gets a legacy context. Users can still pick `videotoolbox-copy` in Settings (needed with CPU filters such as rotate/flip, as on Windows). Linux passes Qt's X11 `Display*` (`MPV_RENDER_PARAM_X11_DISPLAY`) or Wayland `wl_display*` (`MPV_RENDER_PARAM_WL_DISPLAY`) when Qt runs on xcb/wayland, for VA-API interop.
- **Tests:** `tst_mpvengine` runs on macOS/Linux too. It drives `MpvRenderContext` with a `QOffscreenSurface` + `QOpenGLContext` + `QOpenGLFramebufferObject` and asserts real pixels; `MpvGlWidget` is exercised unshown through `grabFramebuffer()`, including its orientation against mpv's own screenshot of the same paused frame. macOS needs the `cocoa` plugin for OpenGL (`offscreen` has none there): the test sets `QT_MAC_DISABLE_FOREGROUND_APPLICATION_TRANSFORM` and `AA_PluginApplication`, so the process stays `BackgroundOnly` (no Dock icon, never activated) and creates no window. On Linux it stays on `offscreen` (GLX needs a reachable X display) and skips with the reason when no GL context can be created.

**Consequences**
- ADR-003's "Qt cannot draw over the video" does not apply on macOS/Linux: the picture is composited by Qt. The fullscreen overlay window (ADR-019) still works there unchanged; it could become a plain child widget on these platforms, which is not done yet.
- Every frame goes through Qt's widget compositor (one extra full-window texture blit). Acceptable for a desktop player; a dedicated `QWindow` would avoid it at the cost of input/overlay plumbing.
- `app/main.cpp` must call `MpvEngine::setDefaultSurfaceFormat()` before `QApplication` on macOS/Linux; without it playback works but decoding falls back to copy-back on macOS.
- Not verified at the time of writing: on-screen behaviour in the real app (resize, HiDPI scaling, fullscreen, moving between screens, hidden/minimised window) and any Linux run (X11, Wayland, VA-API).

---

## ADR-023 — Identity: the Y-cut play mark, app icons, welcome screen

**Status:** Accepted (supersedes the icon of ADR-018: the teal tile and white "Y" monogram are gone)

**Context:** After the move to the monochrome YBZ Design System the app had no mark of its own: a leftover teal icon, no `.icns` (the bundle showed the generic app icon), no icon in the Linux desktop entry, and an empty black rectangle when nothing was loaded.

**Decision**
- **Mark:** a play triangle with rounded corners, cut into three facets by an upright "Y" (the cuts are the letter; the arms aim at the top-left corner and its mirror, opened 10° further so they leave through straight edges and no facet ends in a needle point). Read as a solid it is also a cube seen from a corner. The facets are lit from above: white, light grey (`#d8d8dc`), mid grey (`#8a8a8e`), on a near-black (`#0b0b0c`) rounded tile with a `#2c2c2e` hairline edge so it holds on a black Dock or taskbar. Monochrome, like Quarry's slabs and FlipClock's tiles ("logos are not icons", YBZ iconography). Sizes up to 32 px use a hand-hinted cut (bigger triangle, wider cut, lighter left facet).
- **One source:** `scripts/make_icon.py` computes the geometry and writes the master `app/resources/y-player.svg` (plain filled polygons only, so resvg, librsvg and QtSvg agree), then renders `y-player.png` (1024), `y-player.ico` (16–256, PNG entries, used by `y-player.rc`), `y-player.icns` (Big Sur grid: 824/1024 tile, transparent margin, via `iconutil`), `y-player-macos.png` and the `hicolor/` set (16–512 + scalable). It needs `resvg-py` in a venv; the outputs are committed, so builds never run it. `ui/WelcomeView.cpp` paints the same geometry with QPainter (no QtSvg dependency); its `kMark*` constants must match the script.
- **Wiring:** macOS bundles the `.icns` (`MACOSX_BUNDLE_ICON_FILE`, `CFBundleIconFile`). `main.cpp` sets the window icon from the qrc: the padded macOS tile on macOS (it also replaces the Dock icon at run time), the full-bleed sizes elsewhere. Linux: the desktop entry says `Icon=y-player` and `app/CMakeLists.txt` installs the hicolor set under `share/icons/hicolor`.
- **Welcome screen:** `ui/WelcomeView` fills the video area while nothing is loaded: the mark, the "Y-Player" wordmark (system font, bold, -0.03 em), a one-line tagline, a YBZ drop zone (dashed `border-input`; drag-over solid `text-primary` on `state-active`, instantly), the one primary *Open…* button and up to five recent files (name, folder with `~`). It reads `currentPalette()` at paint time (the system palette under Windows high contrast), so theme changes repaint it. In a short window the recent rows go first, then the mark; it never sets a minimum size on the window. The only motion: every 7 s the light moves to the next facet in a 300 ms cross-fade; none when hidden or under `reducedMotion()` (ui/Theme.h). Enter and Space on the focused drop zone or a recent row open it, overriding the window's play/pause and fullscreen shortcuts only while focused.

**Consequences**
- Changing the mark means editing the numbers in two places (`make_icon.py`, `WelcomeView.cpp`) and re-running the script.
- Run-in-place Linux builds do not install the icon theme files, so the desktop entry shows a generic icon until `cmake --install` (or a package) puts them in place.
- Not verified at the time of writing: the `.ico` in Windows Explorer and the taskbar, and the Linux desktop entry icon in a real desktop.

---

## ADR-024 — Chrome: the YBZ Design System in Qt (palette, stylesheet, type, icons, tracks)

**Status:** Accepted. Supersedes the brand colours and theming of ADR-007 and ADR-018 (the near-black #0E0F12 / #E6E8EC palettes, the teal accent #19C3B4 / #0E8F84, the slider-only stylesheet, the Segoe icon-font glyphs). The app icon is ADR-023.

**Context:** The UI was stock Fusion with a teal accent: no type scale, no spacing rhythm, icon-font glyphs that exist only on Windows. The user's products share one look, the YBZ Design System (repo `YBZ-Design-System`: `DESIGN.md`, `dist/css/tokens.css`, `dist/qt/ybz_tokens.py`, `docs/platforms/qt.md`).

**Decision**
- **Tokens:** `ui/YbzTokens.h` mirrors YBZ 1.0.0 by name and value: the `--c-*` palette for dark and light (black, white, greys; `#ff3b30` only for errors and destructive actions), spacing (4 px grid), radii, integer type sizes and tracking, motion durations, icon sizes, and the precomputed primary-button hover/pressed greys. Y-Player-only values are marked as extensions: the macOS/Linux increased-contrast palettes and the track geometry. A value changes in the design system first, then here.
- **Theme (`ui/Theme.cpp`):** Fusion + a `QPalette` + one application stylesheet generated from the tokens. Dark, Light and Follow-the-system (live); Windows high contrast keeps the native style and system colours (ADR-018 rule kept); macOS/Linux increased contrast use the pure black/white extension palettes. No gradients, shadows or glows.
- **Roles, not inline colours:** widgets opt in with dynamic properties (`ybzRole` on labels, `ybzVariant` on buttons) and object names (`ybzControlBar`, `ybzSidebar`, `ybzFooter`, …). The accept button of a `QDialogButtonBox` and a message-box default become the one primary button automatically. An application event filter (the "typesetter" of `docs/platforms/qt.md`) applies what QSS cannot: role sizes and weights, tracking, uppercase micro-labels and table headers. It runs after the stylesheet has polished a widget, because polishing re-resolves the font.
- **Type:** the platform system font (macOS `.AppleSystemUIFont`, Windows Segoe UI Variable / Segoe UI, Linux the desktop font), nothing bundled, greyscale antialiasing, tabular figures app-wide so time readouts and counts do not jitter.
- **Icons:** hand-drawn outline SVGs in `ui/icons/` (24 grid, one 1.5 stroke, round caps and joins), parsed by a small built-in reader (no QtSvg dependency) and tinted from the palette when painted, so they follow theme changes without being re-created. Optical sizing keeps the drawn line at least 1.15 logical px at 14–18 px. Check marks and arrows that QSS can only draw from files are painted into a per-process temporary directory.
- **Tracks:** `TrackSlider` / `SeekSlider` paint the timeline and volume themselves: a 3 px track, 5 px with a round playhead while hovered, dragged or focused, growing over `motion.hover` (150 ms), instantly under reduced motion (macOS "Reduce motion", Windows UI effects off).

**Consequences**
- `MainWindow.cpp` must opt the control bar, time readout, status label and volume slider into the roles (done in the wiring commit; no inline colours remain).
- QSS has no transitions: only the tracks animate; every other state change is instant.
- Not verified at the time of writing: Windows (Segoe metrics, high contrast, MSVC `/W4`, clang-tidy), Linux, real HiDPI screens (checked only at `QT_SCALE_FACTOR=2` offscreen), and the macOS reduced-motion read.

---

## ADR-025 — Release packaging: zip, dmg and AppImage from one tag

**Status:** Accepted

**Context:** Builds ran only in place against the developer's Qt and libmpv (`deps/` on Windows, Homebrew, distro packages). Nothing could be handed to someone without those installed, and there was no release process.

**Decision**
- **Trigger:** `.github/workflows/release.yml`. A pushed tag `vX.Y.Z[-suffix]` builds the three packages and publishes a GitHub Release with `gh release create` (`contents: write` on that job only; a suffix marks a pre-release). `workflow_dispatch` builds the same packages as workflow artifacts and never publishes, even from a tag ref. The version comes from the tag (without `v`) and must equal `project(VERSION)` in `CMakeLists.txt`, because the app reports that number (`--version`, About box, `Info.plist`); a dispatch uses the CMake version.
- **Scripts in `packaging/`, runnable locally**, output under `build/package/` (gitignored). The workflow only installs dependencies and calls them.
- **Windows** (`packaging/windows/make-zip.ps1`): `Y-Player-<v>-windows-x64.zip` with the exe, `libmpv-2.dll`, a fresh windeployqt run (same switches as the dev build) and the app-local MSVC runtime DLLs from the Visual Studio redist folder, so no VC++ redistributable install is needed.
- **macOS** (`packaging/macos/make-dmg.sh`): `Y-Player-<v>-macos-arm64.dmg`. `macdeployqt -no-plugins` copies the Qt frameworks and libmpv's closure; the plugin set is explicit (cocoa, offscreen for headless smoke runs, macstyle) because Homebrew's full set pulls in QtQml/Quick/Pdf/Svg/VirtualKeyboard and leaves unresolvable references. `qt.conf` points Qt at `Contents/PlugIns`. `packaging/macos/bundle_dylibs.py` then walks every load command from the executable and each plugin, copies whatever still resolves outside the bundle, rewrites install names to `@rpath`, removes host `LC_RPATH`s, and deletes libraries nothing reaches; its `check` mode fails on any host path, unresolved reference or orphan. Everything is ad-hoc signed inside out (`codesign --force --deep -s -` last). dylibbundler was not needed. No Developer ID, no notarization: users clear the quarantine attribute (`xattr -dr com.apple.quarantine`) or allow the app under System Settings → Privacy & Security → Open Anyway (right-click → Open only up to macOS 14); the release notes say how.
- **Linux** (`packaging/linux/make-appimage.sh`): `Y-Player-<v>-x86_64.AppImage`. `cmake --install` fills the AppDir (new install rules in `app/CMakeLists.txt`: the binary and `packaging/linux/y-player.desktop`, next to the existing hicolor icons); linuxdeploy `1-alpha-20251107-1` and linuxdeploy-plugin-qt `1-alpha-20250213-1`, pinned by SHA-256, bundle Qt (xcb + offscreen platform plugins) and libmpv with its dependencies. `APPIMAGE_EXTRACT_AND_RUN=1` (no FUSE on runners), `NO_STRIP=1`. The script ends with an offscreen `--version` run of the AppImage.

**Consequences**
- Releasing = bump `project(VERSION)`, commit, tag `vX.Y.Z`, push the tag.
- The AppImage needs glibc ≥ the build host's (Ubuntu 24.04, 2.39); the dmg needs a macOS at least as new as the Homebrew bottles' target (the runner's), Apple silicon only.
- The packages are only as reproducible as their inputs: Homebrew and apt versions float; Qt 6.9.3 (Windows, Linux) and libmpv (Windows) are pinned.
- Not verified at the time of writing: the zip and the AppImage (only CI builds them), the dmg on a second Mac, Wayland (the AppImage ships xcb only and relies on XWayland), and file associations from inside an AppImage (`platform/linux/FileAssociations.cpp` writes the temporary mount path into the desktop entry instead of `$APPIMAGE`).
