#include "platform/WindowStyle.h"

#include <QGuiApplication>

#import <AppKit/AppKit.h>

namespace yp::platform {
namespace {

// On the cocoa platform plugin winId() is the NSView* of the widget. Under other QPA plugins
// (offscreen, minimal: tests, headless runs) it is an opaque id that must not be dereferenced.
NSWindow* windowOf(quintptr window) {
    if (window == 0 || QGuiApplication::platformName() != QLatin1String("cocoa")) return nil;
    NSView* view = (__bridge NSView*)reinterpret_cast<void*>(window);  // NOLINT(performance-no-int-to-ptr)
    return view.window;
}

}  // namespace

void setAlwaysOnTop(quintptr window, bool on) {
    if (NSWindow* w = windowOf(window)) w.level = on ? NSFloatingWindowLevel : NSNormalWindowLevel;
}

void setBorderless(quintptr window, bool on) {
    NSWindow* w = windowOf(window);
    if (w == nil) return;
    // Dropping the titled style hides the title bar and traffic lights; the window stays resizable.
    NSWindowStyleMask mask = w.styleMask;
    mask = on ? (mask & ~NSWindowStyleMaskTitled) : (mask | NSWindowStyleMaskTitled);
    w.styleMask = mask | NSWindowStyleMaskResizable;
}

bool highContrastEnabled() {
    return [[NSWorkspace sharedWorkspace] accessibilityDisplayShouldIncreaseContrast] == YES;
}

}  // namespace yp::platform
