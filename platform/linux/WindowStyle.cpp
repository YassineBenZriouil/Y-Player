#include "platform/WindowStyle.h"

#include <QGuiApplication>
#include <QStyleHints>
#include <QWindow>
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
#include <QAccessibilityHints>
#endif

namespace yp::platform {
namespace {

// X11 and Wayland have no portable "native handle" API like HWND/NSWindow, so find the QWindow
// that owns the id and change its flags there. QWindow::setFlags updates the existing platform
// window (xcb: _NET_WM_STATE_ABOVE and Motif decoration hints) without recreating it, unlike
// QWidget::setWindowFlags (ADR-015). The widget's own flag copy is not updated, so a later
// QWidget::setWindowFlags would drop these changes; MainWindow never calls it.
QWindow* windowOf(quintptr window) {
    if (window == 0 || qGuiApp == nullptr) return nullptr;
    for (QWindow* w : QGuiApplication::topLevelWindows()) {
        if (w->handle() != nullptr && w->winId() == window) return w;  // handle() first: winId() would create one
    }
    return nullptr;
}

}  // namespace

// Wayland compositors ignore stay-on-top requests from clients; this works on X11 only.
void setAlwaysOnTop(quintptr window, bool on) {
    if (QWindow* w = windowOf(window)) w->setFlag(Qt::WindowStaysOnTopHint, on);
}

// Frameless removes the whole decoration (the window manager owns the resize border on X11).
void setBorderless(quintptr window, bool on) {
    if (QWindow* w = windowOf(window)) w->setFlag(Qt::FramelessWindowHint, on);
}

// Best effort: Qt 6.10+ reads the desktop's contrast preference (GNOME/KDE through the platform
// theme); earlier Qt has no portable source, so this reports false.
bool highContrastEnabled() {
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
    return qGuiApp != nullptr &&
           QGuiApplication::styleHints()->accessibility()->contrastPreference() == Qt::ContrastPreference::HighContrast;
#else
    return false;
#endif
}

}  // namespace yp::platform
