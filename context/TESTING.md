# Testing

## Running

Windows (`cmd.exe`):

```bat
scripts\build.cmd            :: Debug build + all tests
scripts\build.cmd ci         :: Release + clang-tidy + all tests (GitHub Actions sets YP_SKIP_INTEGRATION=1: unit tests only)
ctest --preset debug -L integration   :: only the playback integration test
ctest --preset debug -LE integration  :: only the fast unit tests
```

Run a single test executable directly with `build\<preset>\bin\tst_<name>.exe`. It needs `deps\qt\6.9.3\msvc2022_64\bin` on `PATH` and `QT_PLUGIN_PATH` pointing at that install's `plugins`; ctest sets both.

macOS / Linux (ADR-020):

```sh
scripts/build.sh                               # Debug build + all tests
scripts/build.sh ci                            # Release + unit tests (same as GitHub Actions)
ctest --preset mac-debug -LE integration       # unit tests (linux-debug on Linux)
```

Run a single test directly with `QT_QPA_PLATFORM=offscreen build/mac-debug/bin/tst_<name>`; Qt and libmpv resolve through the build rpath, and ctest sets `QT_QPA_PLATFORM=offscreen` so no test ever shows a window. The one exception is `tst_mpvengine` on macOS: ctest runs it on the `cocoa` plugin (the only one with OpenGL there), and the test makes itself a background-only process (`QT_MAC_DISABLE_FOREGROUND_APPLICATION_TRANSFORM`, `AA_PluginApplication`: no Dock icon, never activated) and never creates a window. Run it directly with `QT_QPA_PLATFORM=cocoa build/mac-debug/bin/tst_mpvengine`.

## Suites

| Test | Kind | Covers |
|------|------|--------|
| `tst_logging` | unit | record format, one line per record, size rotation, bounded file count, install/shutdown |
| `tst_playbackstate` | unit | every `PlaybackState` transition rule and a typical session |
| `tst_timeformat` | unit | time labels, hour layout, NaN/inf/negative input, ms clamping, seek-target clamping |
| `tst_playlist` | unit | next/previous across repeat modes, shuffle visits every entry once and retraces, index fix-ups on insert/remove/move, 100 000-entry list speed |
| `tst_playlistio` | unit | M3U/M3U8/PLS parsing (comments, BOM, relative paths, `file://`, skipped network URLs, legacy code pages, malformed input), save/load round trips |
| `tst_library` | unit | recent files (dedupe, cap, order), resume policy/LRU/JSON, speed and delay steps, A-B cycling, aspect parsing |
| `tst_shortcutmap` | unit | default keys are unique and match `INIT.md` §12, duplicate rejection, override save/restore (including swaps and bad entries), reset |
| `tst_mpvinfo` | unit | the loaded libmpv library matches the headers |
| `tst_systeminfo` | unit | OS/CPU/GPU queries, plausible process age |
| `tst_mpvengine` | integration | real libmpv playback, muted: in a 320×240 window on Windows; on macOS/Linux through the render API (ADR-022) into an offscreen 320×240 FBO, never a window. **Render API (macOS/Linux):** every codec draws frames with > 50 % non-black pixels, `open()` held until the renderer exists (start position kept), renderer replaced while playing (playback continues, picture returns), the real `MpvGlWidget` unshown via `grabFramebuffer()` (picture, orientation vs mpv's screenshot of the paused frame, widget-first and engine-first teardown), diagnostics report `libmpv`. Also covers the 4 codecs/containers, a Unicode path, unplayable files, pause/seek/end/stop/replay, volume/mute, **100 open/stop cycles** and **20 engine lifecycles** with handle/thread growth checks, teardown time < 1 s, the COM-apartment regression (ADR-011, Windows). **Phase 5:** track listing/switching, external (UTF-8/RTL), malformed and missing subtitles, chapters, start position, speed/delay clamping, exact frame stepping, A-B loop, PNG screenshots, aspect/rotate/flip while playing, audio devices and channel layouts |

The integration test media lives in `tests/media/` (committed, ADR-013), and `tests/media/generate.sh` regenerates it. It includes `multitrack.mkv` (2 audio tracks, 2 subtitle tracks, 3 chapters), `external_rtl.srt` and `malformed.srt`.

## Environments

- **Developer machine (Windows 11, RTX 3050):** every suite passes, and hardware decoding (`d3d11va`) is active for all 4 test codecs.
- **macOS (Apple silicon, Homebrew Qt 6.12 + mpv 0.42):** every suite passes, `tst_mpvengine` included (27 cases, about 26 s), on an OpenGL 4.1 core context with `videotoolbox` hardware decoding for all 4 test codecs. The process stays `BackgroundOnly` and never takes focus. Only the headless render path is automated. Headless captures of the real `MainWindow` + `MpvGlWidget` (`grabFramebuffer`) show correct frames, but the picture on screen in the real app window has not been checked yet.
- **Linux (GitHub Actions `ubuntu-24.04`, Qt 6.9.3 from aqtinstall, apt libmpv):** unit tests only (CI excludes `integration` on every OS). `tst_mpvengine` runs where `offscreen` can create a GLX context (an X display is reachable) and otherwise skips with "no OpenGL context on the "offscreen" platform plugin". Never run on Linux yet.
- **GitHub Actions `windows-2025`:** no GPU and no audio device. D3D11 falls back to WARP there, and `tst_mpvengine` crashed on the hosted runners (after about 95–110 s, with no output), so CI sets `YP_SKIP_INTEGRATION=1` and runs unit tests only. The integration test runs locally on real hardware only. Where mpv cannot create a D3D11 output at all, `tst_mpvengine` **skips** with "no D3D11 video output in this environment (not an engine failure)".

## Manual checks that are not automated yet

- **Drag-and-drop** from Explorer: implemented (`MainWindow::dropEvent`, with mpv's own drop handling disabled) but **not verified yet**. Simulating OLE drag-and-drop reliably needs UI automation (Phase 8). Until then, check it by hand.
- **Fullscreen and double-click input:** verified with simulated input (`SendInput`) during Phase 2, with no test in CI yet.
- **Phase 5 UI, not exercised interactively yet:** the playlist dock (drag-reorder, drop files, Delete), the shortcut and subtitle-style dialogs, borderless and always-on-top, the right-click context menu, recent files, and restoring the session playlist. The logic behind them is unit-tested and the engine side is integration-tested, but the widgets themselves were only checked by building and launching the app (it starts, every action has a handler, and it exits cleanly).

## Benchmarks

Performance testing is separate from the test suites. It is done with `bench/make_corpus.py` and `bench/run_bench.py` (ADR-012). `PERFORMANCE.md` will hold the results once the skipped Phase 3 baseline is run (see `ROADMAP.md`).
