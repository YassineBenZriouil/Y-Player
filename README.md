<div align="center">

<img src="docs/media/icon.png" alt="Y-Player icon: a rounded play triangle cut into three grey facets by an upright Y, on a near-black tile" width="112" height="112" />

# Y-Player

**A fast, hardware-accelerated video player for Windows, macOS and Linux.**

PotPlayer-level depth in a quiet black-and-white interface: libmpv underneath, zero-copy GPU decoding on every platform, and every feature measured rather than guessed.

**[Website](https://ybz-y-player.vercel.app)**

<p>
  <img alt="C++20" src="https://img.shields.io/badge/C%2B%2B-20-111111?style=flat-square" />
  <img alt="Qt 6 Widgets" src="https://img.shields.io/badge/Qt_6-Widgets-111111?style=flat-square" />
  <img alt="libmpv engine" src="https://img.shields.io/badge/engine-libmpv-111111?style=flat-square" />
  <img alt="Windows, macOS and Linux" src="https://img.shields.io/badge/platforms-Windows_·_macOS_·_Linux-111111?style=flat-square" />
  <img alt="Dark and light themes" src="https://img.shields.io/badge/dark_%26_light-themes-111111?style=flat-square" />
  <a href="context/LICENSES.md"><img alt="GPL-3.0-or-later" src="https://img.shields.io/badge/license-GPL--3.0--or--later-1d1d1f?style=flat-square" /></a>
</p>

<p>
  <a href="#highlights">Highlights</a> ·
  <a href="#features">Features</a> ·
  <a href="#see-it-in-action">See it in action</a> ·
  <a href="#download">Download</a> ·
  <a href="#platform-notes">Platform notes</a> ·
  <a href="#getting-started">Getting started</a> ·
  <a href="#architecture">Architecture</a> ·
  <a href="#roadmap">Roadmap</a>
</p>

<br />

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/media/hero-dark.png" />
  <source media="(prefers-color-scheme: light)" srcset="docs/media/hero-light.png" />
  <img src="docs/media/hero-dark.png" alt="Y-Player paused on a dusk landscape with a setting sun over two rows of dark hills; below it the control bar with the timeline, time readout and volume, and a status line naming the file, its resolution, codecs and the active hardware decoder" width="100%" />
</picture>

</div>

<br />

Y-Player is a desktop video player written in C++20 with Qt 6 Widgets, built on libmpv. It plays the files and playlists you already have, decodes on the GPU wherever the hardware allows it, and keeps the deep controls of a power-user player (frame stepping, A-B repeat, per-stream delays, HDR tone mapping, a 10-band equalizer) one menu or one key away. The interface follows the YBZ Design System: black, white and greys, the system font, outline icons, and a dark and a light theme. Nothing is uploaded and there is no account; settings, playlists and resume points stay on your computer.

<br />

## Highlights

<table>
  <tr>
    <td width="50%" valign="top">
      <h3>Fast by design</h3>
      Zero-copy hardware decoding for H.264, HEVC (10-bit), VP9 and AV1: D3D11VA on Windows, VideoToolbox on macOS, VA-API on Linux, with an automatic software fallback. 4K HEVC 10-bit takes about 4 % of one CPU core on a mid-range PC.
    </td>
    <td width="50%" valign="top">
      <h3>Deep controls</h3>
      Frame stepping, fine speed control, A-B repeat, chapters and bookmarks. Audio and subtitle tracks, external subtitles, per-stream delays, aspect presets, rotation, flip and PNG screenshots.
    </td>
  </tr>
  <tr>
    <td valign="top">
      <h3>Picture and sound</h3>
      HDR tone mapping with seven methods, smooth motion, four upscalers, sharpen, denoise and deinterlacing, picture adjustments and a 10-band equalizer. Every filter shows its CPU or GPU cost next to it.
    </td>
    <td valign="top">
      <h3>Made for daily use</h3>
      Playlists with drag and drop, M3U and PLS, repeat, shuffle and session restore. Resume where you stopped, recent files, rendering profiles and fully rebindable shortcuts.
    </td>
  </tr>
  <tr>
    <td valign="top">
      <h3>A clean lifecycle</h3>
      100 open and close cycles leave zero handle or thread growth, and closing the player takes about 60 ms. libmpv is torn down off the UI thread, so the window never hangs on exit.
    </td>
    <td valign="top">
      <h3>Quiet, accessible chrome</h3>
      Black, white and grey only, in a dark, a light or a follow-the-system theme. High and increased contrast, reduced motion, screen-reader labels, full keyboard navigation, English and French.
    </td>
  </tr>
</table>

<br />

## Features

### Playback

- **Hardware decoding** with `hwdec=auto-safe`: the status line and the diagnostics panel show the decoder that is actually active, not the one that was asked for. Copy-back modes are available when a CPU filter needs the frames.
- **Seeking:** 5 s and 30 s steps (both configurable), exact or keyframe seeking, frame-by-frame stepping forwards and backwards.
- **Speed:** slower, faster and back to normal, in fine steps.
- **A-B repeat**, chapters, bookmarks per file, and resume where you stopped (for files longer than a minute).
- **Fullscreen** with floating controls that appear on mouse movement, always-on-top and a borderless window.

### Tracks, subtitles and audio

- **Audio and subtitle tracks**, switched from the menus or with <kbd>A</kbd> and <kbd>S</kbd>.
- **External subtitles** in UTF-8, right-to-left scripts included, with a subtitle style dialog (font, size, colours, outline, position).
- **Per-stream delays** for audio and subtitles.
- **Output device** selection with hot-plug fallback to the system default, and a channel layout choice.
- **10-band equalizer** with presets, plus loudness normalization.

### Picture

- **HDR:** tone mapping with seven methods, peak detection, and HDR passthrough.
- **Smooth motion**, four upscalers, sharpen, denoise and deinterlacing.
- **Adjustments:** brightness, contrast, saturation, gamma and hue.
- **Aspect ratio** presets and custom ratios, rotation, horizontal and vertical flip.
- **Screenshots** as PNG, with or without subtitles.

### Playlists and library

- **Playlist panel** (<kbd>F6</kbd>) with drag and drop to add and reorder, M3U, M3U8 and PLS load and save, repeat (off, one, all) and shuffle.
- **Session restore:** the playlist and position come back on the next start.
- **Welcome screen** while nothing is loaded: a drop zone, one *Open…* button and your last five files.
- **Recent files** in the File menu and on the welcome screen.

### Settings and diagnostics

- **Searchable settings** in thirteen pages, from General and Playback to Rendering, Filters, File associations and Performance, with import and export of everything.
- **Rendering profiles:** save the current engine settings as a profile and switch between them.
- **Diagnostics panel** (<kbd>Ctrl</kbd>+<kbd>I</kbd>): container, codecs, hardware decoder, video output, pixel and surface formats, colour primaries and transfer, measured frame rate, dropped frames and A/V offset, refreshed twice a second while it is open.
- **File associations:** register Y-Player for video, audio and playlist types ("Open with" on Windows, LaunchServices on macOS, `xdg-mime` on Linux).

### Look and language

- **YBZ Design System:** black, white and greys, with `#ff3b30` only for errors. Hand-drawn outline icons tinted from the theme, the platform's system font, tabular figures so time readouts never jitter.
- **Dark, Light or Follow the system**, switched live.
- **Accessibility:** Windows high contrast keeps the native system colours, macOS and Linux increased contrast switch to pure black and white, reduced motion turns off the little motion there is, and every control has a screen-reader label.
- **English and French.**

### Keyboard shortcuts

Every action can be rebound in **Tools › Keyboard Shortcuts** (<kbd>Ctrl</kbd>+<kbd>K</kbd>), and right-clicking the video opens every menu. On macOS, <kbd>Ctrl</kbd> in this table is <kbd>⌘</kbd>.

<details>
<summary><b>Show the default shortcuts</b></summary>
<br />

| Key | Action | Key | Action |
| --- | --- | --- | --- |
| <kbd>Space</kbd> | Play / pause | <kbd>Ctrl</kbd>+<kbd>Space</kbd> | Stop |
| <kbd>←</kbd> <kbd>→</kbd> | Seek 5 s (<kbd>Shift</kbd>: 30 s) | <kbd>PgUp</kbd> <kbd>PgDn</kbd> | Previous / next file |
| <kbd>,</kbd> <kbd>.</kbd> | Previous / next frame | <kbd>[</kbd> <kbd>]</kbd> <kbd>Backspace</kbd> | Slower / faster / normal speed |
| <kbd>↑</kbd> <kbd>↓</kbd> | Volume | <kbd>M</kbd> | Mute |
| <kbd>A</kbd> | Next audio track | <kbd>S</kbd> | Next subtitle track (then off) |
| <kbd>Ctrl</kbd>+<kbd>−</kbd> <kbd>Ctrl</kbd>+<kbd>=</kbd> <kbd>Ctrl</kbd>+<kbd>0</kbd> | Audio delay | <kbd>Z</kbd> <kbd>X</kbd> <kbd>Shift</kbd>+<kbd>Z</kbd> | Subtitle delay |
| <kbd>L</kbd> / <kbd>Shift</kbd>+<kbd>L</kbd> | A-B repeat / clear | <kbd>Ctrl</kbd>+<kbd>PgUp</kbd> <kbd>Ctrl</kbd>+<kbd>PgDn</kbd> | Chapters |
| <kbd>R</kbd> / <kbd>H</kbd> | Repeat mode / shuffle | <kbd>F6</kbd> | Playlist |
| <kbd>F</kbd>, <kbd>Enter</kbd>, double-click | Fullscreen | <kbd>Esc</kbd> | Leave fullscreen |
| <kbd>Ctrl</kbd>+<kbd>E</kbd> (<kbd>Shift</kbd>: no subs) | Screenshot | <kbd>Ctrl</kbd>+<kbd>A</kbd> / <kbd>Ctrl</kbd>+<kbd>R</kbd> | Aspect ratio / rotate |
| <kbd>Ctrl</kbd>+<kbd>T</kbd> / <kbd>Ctrl</kbd>+<kbd>B</kbd> | Always on top / borderless | <kbd>O</kbd>, <kbd>Ctrl</kbd>+<kbd>O</kbd> / <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>O</kbd> | Open / add to playlist |
| <kbd>Alt</kbd>+<kbd>O</kbd> | Load subtitles | <kbd>Ctrl</kbd>+<kbd>S</kbd> / <kbd>Ctrl</kbd>+<kbd>Q</kbd> | Save playlist / quit |
| <kbd>Ctrl</kbd>+<kbd>,</kbd> | Settings | <kbd>Ctrl</kbd>+<kbd>I</kbd> | Diagnostics |
| <kbd>B</kbd> | Add bookmark | | |

</details>

<br />

## See it in action

<div align="center">
  <img src="docs/media/demo.gif" alt="A ten-second walkthrough in the dark theme: the welcome screen with recent files, a dusk landscape playing with the sun sinking towards the hills, the playlist panel, the settings window over the paused video, then the window switched to the light theme" width="100%" />
  <br />
  <sub>Welcome, playback, playlist, settings and the theme switch. <a href="docs/media/demo.mp4">Watch it as MP4</a>.</sub>
</div>

<br />

<table>
  <tr>
    <td width="50%" align="center" valign="top">
      <picture>
        <source media="(prefers-color-scheme: dark)" srcset="docs/media/welcome-dark.png" />
        <source media="(prefers-color-scheme: light)" srcset="docs/media/welcome-light.png" />
        <img src="docs/media/welcome-dark.png" alt="The welcome screen: the Y-Player mark and wordmark, the tagline Every format. Nothing in the way., a dashed drop zone with an Open button, and a list of recent files" width="100%" />
      </picture>
      <br /><b>Welcome.</b> Drop a file, press Open, or pick a recent one.
    </td>
    <td width="50%" align="center" valign="top">
      <picture>
        <source media="(prefers-color-scheme: dark)" srcset="docs/media/playlist-dark.png" />
        <source media="(prefers-color-scheme: light)" srcset="docs/media/playlist-light.png" />
        <img src="docs/media/playlist-dark.png" alt="Playback with the playlist panel open on the right: six numbered clips, the playing one marked with a play icon, and add, remove and clear buttons below" width="100%" />
      </picture>
      <br /><b>Playlist.</b> Drag to reorder, repeat, shuffle, save as M3U.
    </td>
  </tr>
  <tr>
    <td width="50%" align="center" valign="top">
      <picture>
        <source media="(prefers-color-scheme: dark)" srcset="docs/media/settings-dark.png" />
        <source media="(prefers-color-scheme: light)" srcset="docs/media/settings-light.png" />
        <img src="docs/media/settings-dark.png" alt="The settings window: a search field and thirteen categories on the left, the selected page's options on the right, and Restore Defaults, Apply, Cancel and OK buttons" width="100%" />
      </picture>
      <br /><b>Settings.</b> Searchable, with import and export.
    </td>
    <td width="50%" align="center" valign="top">
      <picture>
        <source media="(prefers-color-scheme: dark)" srcset="docs/media/diagnostics-dark.png" />
        <source media="(prefers-color-scheme: light)" srcset="docs/media/diagnostics-light.png" />
        <img src="docs/media/diagnostics-dark.png" alt="The diagnostics panel: a table of properties for the playing file, including container, video codec, hardware decoder videotoolbox, video output libmpv, size and pixel format" width="100%" />
      </picture>
      <br /><b>Diagnostics.</b> What is really decoding, and how well.
    </td>
  </tr>
  <tr>
    <td width="50%" align="center" valign="top">
      <picture>
        <source media="(prefers-color-scheme: dark)" srcset="docs/media/shortcuts-dark.png" />
        <source media="(prefers-color-scheme: light)" srcset="docs/media/shortcuts-light.png" />
        <img src="docs/media/shortcuts-dark.png" alt="The keyboard shortcuts dialog: every action with its keys, a field to record a new shortcut, and Assign and Default buttons" width="100%" />
      </picture>
      <br /><b>Shortcuts.</b> Every action, rebindable.
    </td>
    <td width="50%" align="center" valign="top">
      <picture>
        <source media="(prefers-color-scheme: dark)" srcset="docs/media/filters-dark.png" />
        <source media="(prefers-color-scheme: light)" srcset="docs/media/filters-light.png" />
        <img src="docs/media/filters-dark.png" alt="The Filters settings page: Sharpen and Denoise with notes on their GPU and CPU cost, and a 10-band equalizer with a preset menu and ten vertical sliders from 31 Hz to 16 kHz" width="100%" />
      </picture>
      <br /><b>Filters.</b> Each one says what it costs.
    </td>
  </tr>
</table>

<sub>Screenshots and the demo come from the real app on macOS, playing synthetic clips generated with FFmpeg (a rendered dusk landscape, gradients, a Mandelbrot zoom, a Game of Life and test patterns).</sub>

<br />

## Download

Each tagged release gets three ready-made builds on the [Releases page](https://github.com/YassineBenZriouil/Y-Player/releases), built by GitHub Actions from the version tag. The file names stay the same in every release:

| Platform | File |
| --- | --- |
| Windows 10 and 11, x64 | `Y-Player-Windows-x64.zip`: unpack anywhere and run `Y-Player.exe` (no installer) |
| macOS, Apple silicon | `Y-Player-macOS-arm64.dmg`: drag Y-Player into Applications |
| Linux, x86-64 | `Y-Player-Linux-x86_64.AppImage`: make it executable and run it |

The builds are not signed with a paid certificate, so Windows and macOS ask you to confirm the first launch. See [Platform notes](#platform-notes).

Until the first release is published, or if you want the latest code, [build it from source](#getting-started); it takes one command once the dependencies are installed.

<br />

Or get it from the **[website](https://ybz-y-player.vercel.app)**.

## Platform notes

### Windows

- Windows 10 or 11, x64. Video goes through mpv's `gpu-next` renderer on **Direct3D 11**, presented straight into a native child window with **D3D11VA** zero-copy decoding: no copy through Qt.
- The `.zip` is not signed with a paid certificate, so SmartScreen may show "Windows protected your PC" the first time. Click **More info → Run anyway**.

### macOS

- Apple silicon. Video goes through mpv's **OpenGL render API** into a Qt OpenGL widget, with **VideoToolbox** zero-copy decoding (IOSurface textures on a 4.1 core context).
- The app is ad-hoc signed but not notarized by Apple, so the first launch needs your approval:
  1. Open the `.dmg` and drag **Y-Player** into **Applications**.
  2. Up to macOS 14: in Applications, **right-click Y-Player → Open**, then **Open** again in the dialog.
  3. On macOS 15 and later, open Y-Player once (it is blocked), then go to **System Settings → Privacy & Security**, scroll to the message about Y-Player, click **Open Anyway** and confirm.
  4. Or, on any version, clear the quarantine flag once in Terminal: `xattr -dr com.apple.quarantine /Applications/Y-Player.app`
- Keyboard shortcuts written with <kbd>Ctrl</kbd> use <kbd>⌘</kbd>.

### Linux

- Video goes through the same **OpenGL render API** as on macOS, with **VA-API** interop when Qt runs on X11 or Wayland. Qt 6.9 or newer and libmpv are required to build.
- Make the AppImage executable (`chmod +x Y-Player-*.AppImage`) and run it. It is built on Ubuntu 24.04 and needs glibc 2.39 or newer.
- Linux is built and unit-tested in CI on Ubuntu 24.04, but playback on a real Linux desktop (X11, Wayland, VA-API) has not been verified yet.

### Where things are stored

Settings, the session playlist, resume points, bookmarks and logs live in one folder, and nothing leaves it:

| OS | Folder |
| --- | --- |
| Windows | `%LOCALAPPDATA%\Y-Player` |
| macOS | `~/Library/Application Support/Y-Player` |
| Linux | `~/.local/share/Y-Player` |

<br />

## Getting started

### Prerequisites

<table>
  <tr>
    <td width="33%" valign="top">
      <h4>Windows</h4>
      Windows 10 or 11, x64, <a href="https://visualstudio.microsoft.com/downloads/">Visual Studio Build Tools</a> with the C++ workload, and Python 3.10 or newer (it fetches the pinned Qt 6.9.3 and libmpv into <code>deps\</code>).
    </td>
    <td width="33%" valign="top">
      <h4>macOS</h4>
      Xcode or the Command Line Tools, and Homebrew:<br /><code>brew install qt mpv ninja pkgconf cmake</code>
    </td>
    <td width="33%" valign="top">
      <h4>Linux</h4>
      A C++20 compiler, CMake, Ninja, pkg-config, <code>libmpv-dev</code>, the GL and xkbcommon headers, and Qt 6.9 or newer.
    </td>
  </tr>
</table>

On Windows the Build Tools install in one line:

```bat
winget install --id Microsoft.VisualStudio.BuildTools --override "--quiet --wait --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"
```

On Debian or Ubuntu:

```bash
sudo apt install build-essential cmake ninja-build pkg-config libmpv-dev \
                 libgl1-mesa-dev libxkbcommon-dev xdg-utils
# Qt 6.9+: qt6-base-dev qt6-tools-dev qt6-l10n-tools where your distribution has it,
# otherwise install Qt with aqtinstall and export CMAKE_PREFIX_PATH=<qt>/gcc_64
```

`python3 scripts/fetch_deps.py` prints these steps for the OS you are on.

### Build and run

```bash
git clone https://github.com/YassineBenZriouil/Y-Player.git
cd Y-Player
```

| | Windows (`cmd.exe`) | macOS and Linux |
| --- | --- | --- |
| Build the app | `build` | `./build.sh` |
| Run it (files and playlists are passed through) | `run "D:\Movies\film.mkv"` | `./run.sh ~/Movies/film.mkv` |
| Build, then run | `build-run` | `./build-run.sh` |

The app lands in `build\release\bin\Y-Player.exe` on Windows, `build/mac-release/bin/Y-Player.app` on macOS and `build/linux-release/bin/Y-Player` on Linux. The first Windows build downloads Qt and libmpv, which takes a few minutes. Close Y-Player before running `build` on Windows: Windows locks a running `.exe`, and `build` tells you if the player is still open.

### Develop and test

| Command | What it does |
| --- | --- |
| `scripts\build.cmd` / `scripts/build.sh` | Debug build and every test |
| `scripts\build.cmd release` / `scripts/build.sh release` | Optimized build and tests |
| `scripts\build.cmd ci` / `scripts/build.sh ci` | What GitHub Actions runs: Release and unit tests, plus clang-tidy with warnings as errors on Windows |
| `ctest --preset debug -LE integration` | Fast unit tests only (`mac-debug` / `linux-debug` off Windows) |
| `ctest --preset debug -L integration` | Only the libmpv playback test |

Presets: `debug`, `release`, `relwithdebinfo`, `ci` on Windows; `mac-debug`, `mac-release`, `linux-debug`, `linux-release` elsewhere. Code compiles with `/W4 /WX` on MSVC and `-Wall -Wextra -Werror` on Clang and GCC. Unit tests run headless (`QT_QPA_PLATFORM=offscreen`); on macOS the playback test renders through OpenGL as a background-only process that never opens a window. See [TESTING.md](context/TESTING.md).

### Package

The release workflow ([`.github/workflows/release.yml`](.github/workflows/release.yml)) runs on a pushed `vX.Y.Z` tag, which must match `project(VERSION)` in `CMakeLists.txt`. The same scripts run locally and write to `build/package/`:

| Platform | Command | Output |
| --- | --- | --- |
| Windows | `powershell -ExecutionPolicy Bypass -File packaging\windows\make-zip.ps1` | `.zip` with the exe, libmpv, Qt and the MSVC runtime |
| macOS | `packaging/macos/make-dmg.sh` | `.dmg` with Qt, libmpv and its FFmpeg libraries bundled, ad-hoc signed |
| Linux | `packaging/linux/make-appimage.sh` | `.AppImage` built with linuxdeploy |

<br />

## Architecture

```
app/          Y-Player executable: startup, logging, benchmark mode
ui/           Qt Widgets: main window, welcome screen, playlist, settings, dialogs, theme, icons
engine/mpv/   libmpv backend behind IPlaybackEngine; the OpenGL render-API widget on macOS/Linux
core/         Pure logic (Qt Core only): state machine, playlist, M3U/PLS, settings, resume, bookmarks
platform/     OS integration behind neutral headers: win/ (Win32, DXGI), mac/ (Cocoa, Metal), linux/ (/proc, xdg)
tests/        Qt Test unit and integration suites, with small committed test clips
bench/        Benchmark corpus generator and runner
```

The UI only talks to playback through `IPlaybackEngine`, so the backend can be swapped, and `ui/` never includes libmpv. Every mpv command is asynchronous, so the UI thread never waits on the engine.

**Two rendering paths, one interface.**

- **Windows:** mpv presents into a native child window with `vo=gpu-next` on Direct3D 11 and D3D11VA decoding. Qt never paints there and nothing is copied.
- **macOS and Linux:** mpv runs with `vo=libmpv` and draws through `mpv_render_context` (OpenGL) into a `QOpenGLWidget` that the engine hands to the UI as a plain widget. On macOS a 4.1 core context lets VideoToolbox frames stay on the GPU; on Linux Qt's X11 or Wayland display is passed to mpv for VA-API.

Details are in [ARCHITECTURE.md](context/ARCHITECTURE.md), and every major choice is an ADR in [DECISIONS.md](context/DECISIONS.md) (ADR-003 for the Windows path, ADR-020 to ADR-022 for the port, ADR-023 and ADR-024 for the identity and the design system, ADR-025 for release packaging).

### Measured, not guessed

On the Windows reference machine (Ryzen 5 5500, RTX 3050, Windows 11 25H2):

- **4K HEVC 10-bit** plays at about **4 % of one CPU core** with D3D11VA.
- **100 open/close cycles** with zero handle or thread growth.
- **Closing** takes about **60 ms**.

`Y-Player --bench-report out.json FILE` measures startup, first frame, dropped frames, A/V offset and seek latency from inside the process, and `bench/run_bench.py` samples CPU, memory and GPU from outside (ADR-012).

### Tech stack

- **C++20** with MSVC 19.51 (VS 2026 Build Tools) on Windows, AppleClang on macOS, GCC or Clang on Linux.
- **[Qt 6](https://www.qt.io) Widgets**: 6.9.3 pinned on Windows, Homebrew Qt on macOS, 6.9 or newer on Linux.
- **[libmpv](https://mpv.io)** (client API 2.5) with **[FFmpeg](https://ffmpeg.org)** and **[libplacebo](https://code.videolan.org/videolan/libplacebo)**.
- **CMake** presets and **Ninja**; **clang-tidy** with warnings as errors in Windows CI.
- **Qt Test** and CTest; GitHub Actions on `windows-2025`, `macos-latest` and `ubuntu-24.04`.
- **YBZ Design System** for the look: Apple-HIG-derived, black and white, system font.

### Documentation

| Document | Contents |
| --- | --- |
| [ARCHITECTURE.md](context/ARCHITECTURE.md) | Modules, threading, rendering paths, settings flow |
| [DECISIONS.md](context/DECISIONS.md) | Architecture decision records (ADR-001 to ADR-025) |
| [TESTING.md](context/TESTING.md) | Test suites and environments |
| [LICENSES.md](context/LICENSES.md) | Third-party components and obligations |
| [ROADMAP.md](context/ROADMAP.md) | Phase status and test checklists |
| [TO_MAC.md](TO_MAC.md) | macOS and Linux port status |

<br />

## Roadmap

| Phase | | Status |
| --- | --- | --- |
| 0–2 | Foundations, build pipeline, playback core | Done |
| 3–4 | Benchmark baseline and pipeline optimization | Harness built, baseline pending |
| 5 | Playlists, tracks, subtitles, audio, shortcuts | Done |
| 6 | Settings, filters, HDR, profiles, diagnostics | Done |
| 7 | Identity, themes, accessibility, translations | In testing |
| — | macOS and Linux port, OpenGL render path | Done on macOS; Linux builds in CI, not yet verified on a desktop |
| 8 | Hardening and reliability | Planned |
| 9 | Packaging and release (zip, dmg, AppImage) | In progress |

Next up: signed and notarized builds so the first-launch warnings go away, Qt-drawn overlays over the video on macOS and Linux, and the benchmark baseline. The full plan is in [PHASES.md](context/PHASES.md) and live status in [ROADMAP.md](context/ROADMAP.md).

<br />

## Credits

Built on [mpv / libmpv](https://mpv.io), [FFmpeg](https://ffmpeg.org), [libplacebo](https://code.videolan.org/videolan/libplacebo) and [Qt](https://www.qt.io). The control icons and the app mark are original work.

<br />

## License

Y-Player is licensed under the **GNU GPL v3.0 or later**, because it builds on GPL-licensed libmpv and FFmpeg. Qt is used under the LGPL-3.0. See [LICENSES.md](context/LICENSES.md) for every third-party component and its obligations. © Yassine Ben Zriouil.

<br />

## Author

Made by **Yassine Ben Zriouil**: [ybz.vercel.app](https://ybz.vercel.app) · [GitHub @YassineBenZriouil](https://github.com/YassineBenZriouil)

<br />

---

<div align="center">
  <sub>Made with care by <a href="https://ybz.vercel.app">YBZ</a>.</sub>
</div>
