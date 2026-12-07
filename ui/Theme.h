#pragma once

#include <QString>

class QApplication;
class QDialogButtonBox;
class QWidget;

namespace yp::ui {

namespace ybz {
struct Palette;
}

// Applies the YBZ Design System look (ADR-024, supersedes the brand colours of ADR-007/018): the
// Fusion style, a palette and an application stylesheet generated from ui/YbzTokens.h, and the
// platform's system UI font with tabular figures. mode: "system" (follow the OS light/dark
// setting), "dark" or "light". With the OS high-contrast setting on, Windows keeps its native style
// and the user's contrast colours untouched; macOS/Linux switch to a pure black/white variant of the
// same stylesheet. Returns true when the effective theme is dark.
//
// Widgets opt into YBZ roles with dynamic properties, set before the first show or followed by
// repolish():
//   QLabel      ybzRole = "title" | "heading" | "label" | "field" | "help" | "status" | "time" |
//               "count" | "error" (type role: size, weight, tracking, uppercase are applied by a
//               typesetter, colours by the stylesheet; "field" only changes the colour)
//   QPushButton ybzVariant = "primary" | "danger" (accept buttons of a QDialogButtonBox and a
//               QMessageBox's default button become "primary" automatically)
//   QLineEdit   ybzInvalid = true (error edge)
//   objectName  "ybzControlBar" (player control bar), "ybzPanelHeader" / "ybzPanelFooter" (dock
//               panels), "ybzPlaylist" (playlist view), "ybzSidebarPane" / "ybzSidebar" (settings
//               categories), "ybzFooter" (dialog button row), "ybzDivider" (1 px rule)
bool applyTheme(QApplication& app, const QString& mode);

// Token palette of the theme applied last (dark before the first applyTheme call).
[[nodiscard]] const ybz::Palette& currentPalette();

// True while Windows high contrast is on: the system palette is in use and tokens must not be.
[[nodiscard]] bool nativeContrastActive();

// True when the OS asks for reduced motion (macOS "Reduce motion"; Windows "animate controls" off).
// Read on applyTheme. Every YBZ duration becomes 0 then.
[[nodiscard]] bool reducedMotion();

// A --ybz-motion-duration-* value in ms, or 0 under reduced motion.
[[nodiscard]] int motionMs(int tokenMs);

// Wraps a dialog's button box in the YBZ footer (objectName "ybzFooter": the dialog surface with a
// hairline above it and the dialog's 24 px side padding) and returns the footer, for the dialog's
// root layout, whose own margins should then be 0.
[[nodiscard]] QWidget* dialogFooter(QDialogButtonBox* buttons, QWidget* parent);

// Re-evaluates the stylesheet on `widget` after one of its dynamic properties (e.g. "ybzRole",
// "ybzVariant") changed; Qt does not re-match selectors on its own.
void repolish(QWidget* widget);

}  // namespace yp::ui
