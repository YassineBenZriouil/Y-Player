#!/usr/bin/env bash
# Build a self-contained, ad-hoc signed Y-Player.app and wrap it in a .dmg (ADR-025).
#   packaging/macos/make-dmg.sh [version]
# version defaults to the CMake project version. Output: build/package/Y-Player-<version>-macos-<arch>.dmg
# YP_SKIP_BUILD=1 packages the existing build/mac-release without rebuilding.
# Needs Homebrew qt + mpv (the same as the build) and Xcode command line tools. Never opens the app.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
HERE="$ROOT/packaging/macos"
VERSION="${1:-$(sed -nE 's/^project\(YPlayer VERSION ([0-9.]+).*/\1/p' "$ROOT/CMakeLists.txt")}"
ARCH="$(uname -m)"
PRESET="mac-release"
BUILT_APP="$ROOT/build/$PRESET/bin/Y-Player.app"
STAGE="$ROOT/build/package/macos"
APP="$STAGE/dmgroot/Y-Player.app"
DMG="$ROOT/build/package/Y-Player-$VERSION-macos-$ARCH.dmg"

[[ -n "$VERSION" ]] || { echo "error: could not read the project version" >&2; exit 1; }

if [[ "${YP_SKIP_BUILD:-}" != "1" ]]; then
  cmake --preset "$PRESET"
  cmake --build --preset "$PRESET" --target y-player
fi
[[ -d "$BUILT_APP" ]] || { echo "error: $BUILT_APP not found; build first" >&2; exit 1; }

# Qt tools from the Qt the build used (Homebrew by default; QT_DIR overrides).
QT_PREFIX="${QT_DIR:-$(brew --prefix qt)}"
MACDEPLOYQT="$QT_PREFIX/bin/macdeployqt"
QT_PLUGINS="$("$QT_PREFIX/bin/qtpaths" --query QT_INSTALL_PLUGINS)"
[[ -x "$MACDEPLOYQT" && -d "$QT_PLUGINS" ]] || { echo "error: Qt tools not found under $QT_PREFIX" >&2; exit 1; }

echo "== staging $APP"
rm -rf "$STAGE"
mkdir -p "$STAGE/dmgroot"
ditto "$BUILT_APP" "$APP"

echo "== macdeployqt (Qt frameworks, libmpv and its dylibs)"
# -no-plugins: the plugin set is chosen below. Homebrew's full set drags in QtQml/Quick/Pdf/Svg/
# VirtualKeyboard and leaves unresolvable references behind.
"$MACDEPLOYQT" "$APP" -no-plugins -no-codesign -verbose=1

echo "== Qt plugins"
# cocoa: the real platform. offscreen: headless smoke runs. macstyle: native widgets style.
for plugin in platforms/libqcocoa.dylib platforms/libqoffscreen.dylib styles/libqmacstyle.dylib; do
  mkdir -p "$APP/Contents/PlugIns/$(dirname "$plugin")"
  cp "$QT_PLUGINS/$plugin" "$APP/Contents/PlugIns/$plugin"
done
# Without qt.conf QtCore would look for plugins in its build prefix (Homebrew) instead of the bundle.
printf '[Paths]\nPlugins = PlugIns\n' > "$APP/Contents/Resources/qt.conf"

echo "== bundling remaining dylibs"
YP_QT_LIB_DIR="$QT_PREFIX/lib" python3 "$HERE/bundle_dylibs.py" fix "$APP"

echo "== ad-hoc signing"
# Inside out (every edit above invalidated the original signatures), then the bundle itself.
find "$APP/Contents/Frameworks" "$APP/Contents/PlugIns" -type f \( -name '*.dylib' -o -perm -u+x \) -print0 |
  while IFS= read -r -d '' f; do
    if file -b "$f" | grep -q 'Mach-O'; then codesign --force --sign - "$f"; fi
  done
for fw in "$APP"/Contents/Frameworks/*.framework; do
  [[ -d "$fw" ]] && codesign --force --sign - "$fw"
done
codesign --force --deep --sign - "$APP"

echo "== verifying"
python3 "$HERE/bundle_dylibs.py" check "$APP"
codesign --verify --deep --strict --verbose=1 "$APP"

echo "== dmg"
ln -s /Applications "$STAGE/dmgroot/Applications"
rm -f "$DMG"
hdiutil create -volname "Y-Player $VERSION" -srcfolder "$STAGE/dmgroot" -fs HFS+ -format UDZO -ov "$DMG" >/dev/null
hdiutil verify "$DMG"
echo
echo "Package OK: $DMG"
