#pragma once

// YBZ Design System tokens for Y-Player (ADR-024).
//
// These values mirror the YBZ Design System 1.0.0 (repo YBZ-Design-System): the colour palette is
// `dist/css/tokens.css` (`--c-*` names, dark in `:root`, light in `:root.light`), and the Qt-only
// integer sizes and the precomputed button states are `dist/qt/ybz_tokens.py`. Keep them identical:
// a value that needs to change is changed in the design system first, then copied here. Field names
// follow the `--c-*` variables (`--c-surface-1` -> surface1, `--c-text-4` -> text4) with the
// semantic `--ybz-color-*` role in the comment.

#include <cstdint>

namespace yp::ui::ybz {

// One theme's colours as 0xRRGGBB. Black, white and greys only; `error` is the only hue.
struct Palette {
    bool dark;
    std::uint32_t bg;            // --c-bg          bg-page, bg-recessed (inputs, wells, video ground)
    std::uint32_t surface1;      // --c-surface-1   surface-chrome (control bar, menus, sidebars)
    std::uint32_t surface2;      // --c-surface-2   surface-card (dialogs, panels)
    std::uint32_t border;        // --c-border      border-default (structural edges)
    std::uint32_t borderSub;     // --c-border-sub  border-subtle (hairline dividers, card edges)
    std::uint32_t borderIn;      // --c-border-in   border-input (inputs, ghost buttons)
    std::uint32_t hover;         // --c-hover       state-hover
    std::uint32_t active;        // --c-active      state-active (selected / pressed fill)
    std::uint32_t text1;         // --c-text-1      text-primary, focus-ring, icon-active
    std::uint32_t text2;         // --c-text-2      text-secondary
    std::uint32_t text3;         // --c-text-3      text-tertiary
    std::uint32_t text4;         // --c-text-4      text-muted (labels, help text, idle icon buttons)
    std::uint32_t text5;         // --c-text-5      text-ghost, icon-inactive
    std::uint32_t text6;         // --c-text-6      text-disabled, text-placeholder
    std::uint32_t btnBg;         // --c-btn-bg      action-bg (the one primary button)
    std::uint32_t btnText;       // --c-btn-text    action-text
    std::uint32_t btnHover;      // ybz_tokens.py btn_hover: action-bg at opacity 0.85 over surface-card
    std::uint32_t btnPressed;    // ybz_tokens.py btn_pressed: action-bg at opacity 0.65 over surface-card
    std::uint32_t error;         // --c-error       error-border: #ff3b30, errors and destructive only
    std::uint32_t errorText;     // --c-error-text  error-text
    std::uint32_t selection;     // --c-selection   selection-bg
    std::uint32_t selectionText; // selection-text
};

inline constexpr Palette kDark{
    .dark = true,
    .bg = 0x000000,
    .surface1 = 0x0a0a0a,
    .surface2 = 0x111111,
    .border = 0x1a1a1a,
    .borderSub = 0x1e1e1e,
    .borderIn = 0x2a2a2a,
    .hover = 0x141414,
    .active = 0x1a1a1a,
    .text1 = 0xffffff,
    .text2 = 0xc7c7c7,
    .text3 = 0x999999,
    .text4 = 0x8a8a8a,
    .text5 = 0x6e6e6e,
    .text6 = 0x4a4a4a,
    .btnBg = 0xffffff,
    .btnText = 0x000000,
    .btnHover = 0xdbdbdb,
    .btnPressed = 0xacacac,
    .error = 0xff3b30,
    .errorText = 0xff3b30,
    .selection = 0x4a4a4a,
    .selectionText = 0xffffff,
};

inline constexpr Palette kLight{
    .dark = false,
    .bg = 0xf5f5f7,
    .surface1 = 0xffffff,
    .surface2 = 0xfafafa,
    .border = 0xd5d5d5,
    .borderSub = 0xe5e5e5,
    .borderIn = 0xc7c7c7,
    .hover = 0xf0f0f2,
    .active = 0xe8e8ed,
    .text1 = 0x1d1d1f,
    .text2 = 0x555555,
    .text3 = 0x888888,
    .text4 = 0x6e6e73,
    .text5 = 0x8e8e93,
    .text6 = 0xaeaeb2,
    .btnBg = 0x1d1d1f,
    .btnText = 0xffffff,
    .btnHover = 0x3e3e40,
    .btnPressed = 0x6a6a6c,
    .error = 0xff3b30,
    .errorText = 0x1d1d1f,
    .selection = 0xc7c7c7,
    .selectionText = 0x1d1d1f,
};

// Y-Player extension (not a shared token): the OS "increase contrast" setting on macOS/Linux. Pure
// black and white with every edge and every text tier at full contrast; same roles as above.
inline constexpr Palette kHighContrastDark{
    .dark = true,
    .bg = 0x000000,
    .surface1 = 0x000000,
    .surface2 = 0x000000,
    .border = 0xffffff,
    .borderSub = 0xffffff,
    .borderIn = 0xffffff,
    .hover = 0x1a1a1a,
    .active = 0x333333,
    .text1 = 0xffffff,
    .text2 = 0xffffff,
    .text3 = 0xffffff,
    .text4 = 0xffffff,
    .text5 = 0xffffff,
    .text6 = 0x999999,
    .btnBg = 0xffffff,
    .btnText = 0x000000,
    .btnHover = 0xdbdbdb,
    .btnPressed = 0xacacac,
    .error = 0xff3b30,
    .errorText = 0xff3b30,
    .selection = 0xffffff,
    .selectionText = 0x000000,
};

inline constexpr Palette kHighContrastLight{
    .dark = false,
    .bg = 0xffffff,
    .surface1 = 0xffffff,
    .surface2 = 0xffffff,
    .border = 0x000000,
    .borderSub = 0x000000,
    .borderIn = 0x000000,
    .hover = 0xe8e8ed,
    .active = 0xd5d5d5,
    .text1 = 0x000000,
    .text2 = 0x000000,
    .text3 = 0x000000,
    .text4 = 0x000000,
    .text5 = 0x000000,
    .text6 = 0x6e6e73,
    .btnBg = 0x000000,
    .btnText = 0xffffff,
    .btnHover = 0x3e3e40,
    .btnPressed = 0x6a6a6c,
    .error = 0xff3b30,
    .errorText = 0x000000,
    .selection = 0x000000,
    .selectionText = 0xffffff,
};

// --ybz-space-* (px, 4 px grid).
namespace space {
inline constexpr int s0 = 0;
inline constexpr int half = 2;
inline constexpr int s1 = 4;
inline constexpr int s2 = 8;
inline constexpr int s3 = 12;
inline constexpr int s4 = 16;
inline constexpr int s5 = 20;
inline constexpr int s6 = 24;
inline constexpr int s8 = 32;
inline constexpr int s10 = 40;
}  // namespace space

// --ybz-radius-* (px). Nothing is rounder than 16 except pills.
namespace radius {
inline constexpr int chip = 6;
inline constexpr int tab = 8;
inline constexpr int control = 10;
inline constexpr int card = 16;
}  // namespace radius

// --ybz-size-* and ybz_tokens.py Spacing (px).
namespace size {
inline constexpr int sidebar = 200;          // --ybz-size-sidebar
inline constexpr int control = 40;           // --ybz-size-control
inline constexpr int controlSm = 32;         // ybz_tokens.py control_height_sm (dense desktop forms)
inline constexpr int toolButton = 32;        // ybz_tokens.py tool_button
inline constexpr int navItem = 36;           // ybz_tokens.py nav_item_height
inline constexpr int iconSm = 14;            // --ybz-size-icon-sm
inline constexpr int iconButton = 16;        // --ybz-size-icon-button
inline constexpr int iconMd = 18;            // --ybz-size-icon-md
inline constexpr int checkbox = 16;          // ybz_tokens.py checkbox
inline constexpr int progressHeight = 6;     // --ybz-progress-height
inline constexpr int borderHairline = 1;     // --ybz-border-width-hairline
inline constexpr int borderFocus = 2;        // --ybz-border-width-focus
}  // namespace size

// Type roles in integer px (ybz_tokens.py TEXT_STYLES: rem x 16, rounded) and their tracking in em
// (--ybz-tracking-*). Qt applies tracking through the typesetter in Theme.cpp; QSS cannot.
namespace type {
inline constexpr int micro = 10;
inline constexpr int label = 11;
inline constexpr int caption = 12;
inline constexpr int body = 13;
inline constexpr int value = 14;
inline constexpr int button = 14;
inline constexpr int title = 16;
inline constexpr int heading = 24;
inline constexpr int weightRegular = 400;
inline constexpr int weightMedium = 500;
inline constexpr int weightSemibold = 600;
inline constexpr int weightBold = 700;
inline constexpr double trackingHeadline = -0.04;
inline constexpr double trackingUi = -0.01;
inline constexpr double trackingLabel = 0.12;
}  // namespace type

// --ybz-motion-duration-* (ms). Every duration becomes 0 when reduced motion is requested.
namespace motion {
inline constexpr int hover = 150;
inline constexpr int focus = 200;
inline constexpr int theme = 200;
inline constexpr int dialog = 250;
inline constexpr int layout = 300;
}  // namespace motion

// Icon drawing (docs/foundations/iconography.md): 24 grid, outline, round caps and joins, one
// stroke weight for the whole set (FlipClock's 1.5). Optical sizing in Icons.cpp keeps the drawn
// line at least kIconMinStrokePx logical px wide at small sizes, so 14 and 16 px icons stay crisp.
inline constexpr double kIconGrid = 24.0;
inline constexpr double kIconStroke = 1.5;
inline constexpr double kIconMinStrokePx = 1.15;

// Y-Player extension (not a shared token): the timeline and volume tracks (ui/SeekSlider.cpp).
// Thin at rest, one step thicker with a playhead while hovered, dragged or focused. The growth
// runs for motion::hover and is skipped when reduced motion is on.
namespace track {
inline constexpr int height = 24;        // widget height: the hit area, constant so nothing shifts
inline constexpr double rest = 3.0;      // track thickness at rest
inline constexpr double hover = 5.0;     // track thickness on hover
inline constexpr double playhead = 13.0; // playhead diameter on hover (0 at rest)
}  // namespace track

}  // namespace yp::ui::ybz
