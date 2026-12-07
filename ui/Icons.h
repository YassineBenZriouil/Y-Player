#pragma once

#include <QIcon>

#include <cstdint>

namespace yp::ui {

// Control icons (ADR-024): outline SVGs in ui/icons/, hand-drawn on the YBZ 24 px grid (artwork
// inside 20 x 20) with one 1.5 stroke, round caps and joins, embedded under :/yp/icons/.
enum class Glyph : std::uint8_t {
    Play,
    Pause,
    Stop,
    Previous,
    Next,
    Volume,
    Mute,
    Fullscreen,
    Playlist,
    ExitFullscreen,
    Settings,
    Subtitles,
    Add,
    Remove,
    Close,
    Open,
    Trash,
};

// How an icon is tinted (docs/foundations/iconography.md "Colour").
enum class GlyphTone : std::uint8_t {
    // Icon-only control (tool buttons): text-muted at rest, text-primary on hover and when checked.
    Control,
    // Icon beside a label (menus, lists): icon-inactive at rest, icon-active when selected or hovered.
    Label,
    // Always icon-active (the playing row of the playlist).
    Active,
};

// Icon tinted from the YBZ palette (Theme.h currentPalette()); text-disabled when disabled. The
// colours are read when the icon is painted, so icons follow a theme change on the next repaint;
// re-creating them after applyTheme() (MainWindow::refreshIcons) is harmless but not required. It
// is vector-rendered at the requested size and device pixel ratio with optical sizing (see
// YbzTokens.h kIconMinStrokePx). No QtSvg dependency: the SVG subset the files use (path
// M/L/H/V/C/Q/Z, line, rect, circle, polyline, polygon) is parsed here.
QIcon glyphIcon(Glyph glyph, GlyphTone tone = GlyphTone::Control);

}  // namespace yp::ui
