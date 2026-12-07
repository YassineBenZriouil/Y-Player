#!/usr/bin/env bash
# Build Y-Player and package it as an AppImage with linuxdeploy + linuxdeploy-plugin-qt (ADR-025).
#   packaging/linux/make-appimage.sh [version]
# version defaults to the CMake project version. Output: build/package/Y-Player-<version>-<arch>.AppImage
# Qt: the Qt the build uses must be findable. Set CMAKE_PREFIX_PATH=<qt>/gcc_64 (aqtinstall, as in CI)
# or QMAKE=<qt>/bin/qmake; otherwise qmake6/qmake from PATH. YP_SKIP_BUILD=1 reuses build/linux-release.
# The tools are downloaded once into build/package/tools and checked against pinned SHA-256s.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
VERSION="${1:-$(sed -nE 's/^project\(YPlayer VERSION ([0-9.]+).*/\1/p' "$ROOT/CMakeLists.txt")}"
ARCH="$(uname -m)"
PRESET="linux-release"
BUILD_DIR="$ROOT/build/$PRESET"
PKG="$ROOT/build/package"
STAGE="$PKG/linux"
APPDIR="$STAGE/AppDir"
TOOLS="$PKG/tools"
OUT="$PKG/Y-Player-$VERSION-$ARCH.AppImage"

[[ -n "$VERSION" ]] || { echo "error: could not read the project version" >&2; exit 1; }
[[ "$ARCH" == "x86_64" ]] || { echo "error: only x86_64 is packaged (tool pins below)" >&2; exit 1; }

# Pinned tools (GitHub release assets). Bump the tag and the hash together.
LINUXDEPLOY_TAG="1-alpha-20251107-1"
LINUXDEPLOY_SHA256="c20cd71e3a4e3b80c3483cef793cda3f4e990aca14014d23c544ca3ce1270b4d"
PLUGIN_QT_TAG="1-alpha-20250213-1"
PLUGIN_QT_SHA256="15106be885c1c48a021198e7e1e9a48ce9d02a86dd0a1848f00bdbf3c1c92724"

fetch() {  # fetch <url> <file> <sha256>
  local url="$1" file="$2" sum="$3"
  if [[ ! -f "$file" ]] || ! echo "$sum  $file" | sha256sum -c --status; then
    echo "downloading $url"
    curl -fsSL --retry 3 -o "$file.part" "$url"
    mv "$file.part" "$file"
  fi
  echo "$sum  $file" | sha256sum -c --quiet || { rm -f "$file"; echo "error: checksum mismatch for $file" >&2; exit 1; }
  chmod +x "$file"
}

# ---- Qt
if [[ -z "${QMAKE:-}" ]]; then
  if [[ -n "${CMAKE_PREFIX_PATH:-}" && -x "${CMAKE_PREFIX_PATH%%;*}/bin/qmake" ]]; then
    QMAKE="${CMAKE_PREFIX_PATH%%;*}/bin/qmake"
  else
    QMAKE="$(command -v qmake6 || command -v qmake || true)"
  fi
fi
[[ -x "$QMAKE" ]] || { echo "error: qmake not found; set CMAKE_PREFIX_PATH=<qt>/gcc_64 or QMAKE" >&2; exit 1; }
QT_LIBS="$("$QMAKE" -query QT_INSTALL_LIBS)"
export QMAKE
export LD_LIBRARY_PATH="$QT_LIBS${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
echo "Qt: $("$QMAKE" -query QT_VERSION) ($QMAKE)"

# ---- build and install into the AppDir
cd "$ROOT"
if [[ "${YP_SKIP_BUILD:-}" != "1" ]]; then
  cmake --preset "$PRESET"
  cmake --build --preset "$PRESET" --target y-player
fi
rm -rf "$STAGE"
mkdir -p "$STAGE" "$TOOLS"
cmake --install "$BUILD_DIR" --prefix "$APPDIR/usr"
[[ -x "$APPDIR/usr/bin/Y-Player" ]] || { echo "error: install did not produce usr/bin/Y-Player" >&2; exit 1; }

# The xcb platform plugin's libraries must exist on the host for linuxdeploy-plugin-qt to bundle them;
# list every missing one at once instead of one per linuxdeploy run.
XCB_PLUGIN="$("$QMAKE" -query QT_INSTALL_PLUGINS)/platforms/libqxcb.so"
if missing="$(ldd "$XCB_PLUGIN" | grep 'not found')"; then
  echo "error: libraries needed by $XCB_PLUGIN are missing (install them, e.g. the libxcb-* packages):" >&2
  echo "$missing" >&2
  exit 1
fi

# ---- tools
fetch "https://github.com/linuxdeploy/linuxdeploy/releases/download/$LINUXDEPLOY_TAG/linuxdeploy-x86_64.AppImage" \
  "$TOOLS/linuxdeploy-x86_64.AppImage" "$LINUXDEPLOY_SHA256"
fetch "https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/$PLUGIN_QT_TAG/linuxdeploy-plugin-qt-x86_64.AppImage" \
  "$TOOLS/linuxdeploy-plugin-qt-x86_64.AppImage" "$PLUGIN_QT_SHA256"

# ---- package
# No FUSE on CI runners and in containers: the tools unpack themselves instead of mounting.
export APPIMAGE_EXTRACT_AND_RUN=1
# linuxdeploy's bundled strip is old and fails on newer ELF sections; Release binaries are small anyway.
export NO_STRIP=1
# xcb is deployed by default; offscreen lets the AppImage be smoke-tested headless (`--version` below).
export EXTRA_PLATFORM_PLUGINS="libqoffscreen.so"
export LINUXDEPLOY_OUTPUT_VERSION="$VERSION"
export PATH="$TOOLS:$PATH"  # linuxdeploy finds linuxdeploy-plugin-qt-*.AppImage on PATH too
cd "$STAGE"
"$TOOLS/linuxdeploy-x86_64.AppImage" \
  --appdir "$APPDIR" \
  --desktop-file "$ROOT/packaging/linux/y-player.desktop" \
  --icon-file "$ROOT/app/resources/hicolor/256x256/apps/y-player.png" \
  --icon-file "$ROOT/app/resources/hicolor/scalable/apps/y-player.svg" \
  --plugin qt \
  --output appimage

shopt -s nullglob
produced=("$STAGE"/*.AppImage)
[[ ${#produced[@]} -eq 1 ]] || { echo "error: expected one AppImage in $STAGE, found ${#produced[@]}" >&2; exit 1; }
mv -f "${produced[0]}" "$OUT"
chmod +x "$OUT"

# ---- smoke test: the bundled libmpv must load (--version exits before any window exists)
SMOKE_HOME="$(mktemp -d)"
trap 'rm -rf "$SMOKE_HOME"' EXIT
# LD_LIBRARY_PATH (the build Qt) is dropped so only the AppImage's own libraries can satisfy it.
if ! env -u LD_LIBRARY_PATH -u QT_PLUGIN_PATH HOME="$SMOKE_HOME" XDG_DATA_HOME="$SMOKE_HOME/share" XDG_CONFIG_HOME="$SMOKE_HOME/config" \
     QT_QPA_PLATFORM=offscreen "$OUT" --version; then
  echo "error: the AppImage did not start" >&2
  exit 1
fi
echo
echo "Package OK: $OUT"
