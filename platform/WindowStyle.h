#pragma once

#include <QtGlobal>

namespace yp::platform {

// Window-style changes made directly on the native top-level window (ADR-015, ADR-021). Qt's
// equivalents (QWidget::setWindowFlags) recreate the native window, which would destroy the video
// surface the playback engine presents into. `window` is the top-level widget's winId():
// an HWND on Windows, an NSView* on macOS, an X11 window id (or opaque id) on Linux.
void setAlwaysOnTop(quintptr window, bool on);
// Removes the caption (title bar) but keeps the resizable frame where the platform allows it.
void setBorderless(quintptr window, bool on);
// The OS "high contrast" / "increase contrast" accessibility setting (false when unknown).
bool highContrastEnabled();

}  // namespace yp::platform
