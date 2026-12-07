#include "ui/Theme.h"

#include "platform/WindowStyle.h"
#include "ui/YbzTokens.h"

#include <QAbstractButton>
#include <QApplication>
#include <QDialogButtonBox>
#include <QDir>
#include <QEvent>
#include <QFont>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QImage>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPushButton>
#include <QSettings>
#include <QStyle>
#include <QStyleFactory>
#include <QStyleHints>
#include <QTemporaryDir>
#include <QToolButton>
#include <QWidget>

#include <utility>

namespace yp::ui {
namespace {

struct ThemeState {
    const ybz::Palette* palette = &ybz::kDark;
    bool native = false;
    bool reducedMotion = false;
};

ThemeState& state() {
    static ThemeState s;
    return s;
}

QColor rgb(std::uint32_t value) {
    return QColor::fromRgb(value);
}

QString hex(std::uint32_t value) {
    return QStringLiteral("#%1").arg(value, 6, 16, QLatin1Char('0'));
}

QPalette buildPalette(const ybz::Palette& t) {
    QPalette p;
    p.setColor(QPalette::Window, rgb(t.surface1));
    p.setColor(QPalette::WindowText, rgb(t.text1));
    p.setColor(QPalette::Base, rgb(t.bg));
    p.setColor(QPalette::AlternateBase, rgb(t.surface2));
    p.setColor(QPalette::Text, rgb(t.text1));
    p.setColor(QPalette::Button, rgb(t.surface2));
    p.setColor(QPalette::ButtonText, rgb(t.text1));
    p.setColor(QPalette::BrightText, rgb(t.text1));
    p.setColor(QPalette::ToolTipBase, rgb(t.surface2));
    p.setColor(QPalette::ToolTipText, rgb(t.text1));
    p.setColor(QPalette::PlaceholderText, rgb(t.text6));
    p.setColor(QPalette::Highlight, rgb(t.selection));
    p.setColor(QPalette::HighlightedText, rgb(t.selectionText));
    p.setColor(QPalette::Accent, rgb(t.text1));  // no accent colour in YBZ: checked marks use the ink
    p.setColor(QPalette::Link, rgb(t.text1));
    p.setColor(QPalette::LinkVisited, rgb(t.text2));
    // Fusion's bevel roles: flat, luminance-stepped greys (no light/shadow edges).
    p.setColor(QPalette::Light, rgb(t.borderIn));
    p.setColor(QPalette::Midlight, rgb(t.border));
    p.setColor(QPalette::Mid, rgb(t.borderIn));
    p.setColor(QPalette::Dark, rgb(t.border));
    p.setColor(QPalette::Shadow, rgb(t.bg));
    for (const auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText}) {
        p.setColor(QPalette::Disabled, role, rgb(t.text6));
    }
    p.setColor(QPalette::Disabled, QPalette::Highlight, rgb(t.active));
    p.setColor(QPalette::Disabled, QPalette::HighlightedText, rgb(t.text6));
    return p;
}

// One template for every theme: QSS has no variables, so %name% placeholders are filled from the
// tokens. Fonts of ybzRole labels and table headers are set by the Typesetter below, not here.
// --- Indicator images. QSS draws check marks and arrows only from image files, and Y-Player has no
// QtSvg, so the few it needs are painted here (1x, 2x and 3x PNGs, one set per ink colour) into a
// per-process temporary directory that is removed on exit.

const QString& imageDir() {
    static const QTemporaryDir dir(QDir::tempPath() + QStringLiteral("/yp-ybz-XXXXXX"));
    static const QString path = QDir::fromNativeSeparators(dir.path());
    return path;
}

enum class Mark : std::uint8_t { Check, Down, Up, Right };

// Writes the mark in `color` once (name@2x/@3x for high-density screens) and returns the 1x path.
QString markImage(Mark mark, std::uint32_t color, int logical, double stroke) {
    static const char* const names[] = {"check", "down", "up", "right"};
    const QString base = QStringLiteral("%1/%2-%3-%4").arg(imageDir(), QLatin1String(names[static_cast<int>(mark)]),
                                                          hex(color).mid(1), QString::number(logical));
    const QString file = base + QStringLiteral(".png");
    if (QFileInfo::exists(file)) return file;
    for (const int scale : {1, 2, 3}) {
        QImage image(logical * scale, logical * scale, QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        QPainter p(&image);
        p.setRenderHint(QPainter::Antialiasing);
        p.scale(scale * (logical / 16.0), scale * (logical / 16.0));  // drawn on a 16 grid
        p.setPen(QPen(rgb(color), stroke * 16.0 / logical, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        QPainterPath path;
        switch (mark) {
            case Mark::Check: path.moveTo(4.0, 8.4); path.lineTo(6.8, 11.2); path.lineTo(12.0, 5.2); break;
            case Mark::Down: path.moveTo(4.0, 6.0); path.lineTo(8.0, 10.0); path.lineTo(12.0, 6.0); break;
            case Mark::Up: path.moveTo(4.0, 10.0); path.lineTo(8.0, 6.0); path.lineTo(12.0, 10.0); break;
            case Mark::Right: path.moveTo(6.0, 4.0); path.lineTo(10.0, 8.0); path.lineTo(6.0, 12.0); break;
        }
        p.drawPath(path);
        p.end();
        image.save(scale == 1 ? file : base + QStringLiteral("@%1x.png").arg(scale));
    }
    return file;
}

QString buildStyleSheet(const ybz::Palette& t) {
    QString qss = QStringLiteral(R"(
QMainWindow { background: %surface1%; }
QMainWindow::separator { background: %surface1%; width: 4px; height: 4px; border-left: 1px solid %border%; }
QDialog, QMessageBox { background: %surface2%; }

QToolTip { background: %surface2%; color: %text1%; border: 1px solid %borderIn%; padding: 4px 8px; }

QMenuBar { background: %surface1%; color: %text2%; border-bottom: 1px solid %borderSub%; padding: 2px 4px; }
QMenuBar::item { background: transparent; padding: 4px 8px; border-radius: %rChip%px; }
QMenuBar::item:selected { background: %hover%; color: %text1%; }
QMenuBar::item:pressed { background: %active%; color: %text1%; }
QMenu { background: %surface1%; color: %text1%; border: 1px solid %border%; padding: 4px; }
QMenu::item { padding: 4px 24px 4px 12px; min-height: 20px; border-radius: %rChip%px; background: transparent; }
QMenu::item:selected { background: %active%; color: %text1%; }
QMenu::item:disabled { color: %text6%; }
QMenu::icon { padding-left: 8px; }
QMenu::separator { height: 1px; background: %borderSub%; margin: 4px 8px; }
QMenu::indicator { width: 14px; height: 14px; }
QMenu::indicator:checked { image: url(%imgCheckInk%); }
QMenu::right-arrow { image: url(%imgRight%); width: 10px; height: 10px; }

/* Player chrome: the control bar sits on the chrome surface, one hairline above it. */
QWidget#ybzControlBar { background: %surface1%; border-top: 1px solid %borderSub%; }
QStatusBar { background: %surface1%; color: %text4%; border-top: 1px solid %borderSub%; }
QStatusBar::item { border: none; }
QStatusBar QLabel { color: %text4%; padding: 0 8px; }
QStatusBar QLabel[ybzRole="error"] { color: %errorText%; border-left: 2px solid %error%; padding-left: 8px; }

/* Dock panels (playlist): the chrome surface with a custom header. */
QDockWidget { color: %text1%; }
QDockWidget > QWidget { background: %surface1%; }
QWidget#ybzPanelHeader { background: %surface1%; border-bottom: 1px solid %borderSub%; }
QWidget#ybzPanelFooter { background: %surface1%; border-top: 1px solid %borderSub%; }
QListView#ybzPlaylist { background: %surface1%; border: none; border-radius: 0; padding: 4px; }

QLabel { background: transparent; }
QLabel[ybzRole="title"], QLabel[ybzRole="heading"] { color: %text1%; }
QLabel[ybzRole="label"] { color: %text4%; }
QLabel[ybzRole="help"], QLabel[ybzRole="status"], QLabel[ybzRole="count"] { color: %text4%; }
QLabel[ybzRole="time"], QLabel[ybzRole="field"] { color: %text2%; }
QLabel[ybzRole="error"] { color: %errorText%; }

QPushButton { background: transparent; color: %text4%; border: 1px solid %borderIn%;
    border-radius: %rTab%px; padding: 0 12px; min-height: %ctlInner%px; font-weight: 500; }
QPushButton:hover { color: %text1%; border-color: %text1%; }
QPushButton:pressed, QPushButton:checked { background: %active%; color: %text1%; }
QPushButton:checked { border-color: %text1%; }
QPushButton:focus { border: 2px solid %text1%; padding: 0 11px; }
QPushButton:disabled { color: %text6%; border-color: %borderSub%; }
QPushButton[ybzVariant="primary"] { background: %btnBg%; color: %btnText%; border: 1px solid %btnBg%;
    border-radius: %rControl%px; padding: 0 16px; font-weight: 600; }
QPushButton[ybzVariant="primary"]:hover { background: %btnHover%; border-color: %btnHover%; }
QPushButton[ybzVariant="primary"]:pressed { background: %btnPressed%; border-color: %btnPressed%; }
QPushButton[ybzVariant="primary"]:focus { border: 2px solid %focusGap%; padding: 0 15px; }
QPushButton[ybzVariant="primary"]:disabled { background: %active%; color: %text6%; border-color: %active%; }
QPushButton[ybzVariant="danger"] { color: %text1%; border-color: %error%; border-radius: %rControl%px; }
QPushButton[ybzVariant="danger"]:hover { background: %hover%; }

QToolButton { background: transparent; color: %text4%; border: none; border-radius: %rTab%px; padding: 6px; }
QToolButton:hover { background: %hover%; color: %text1%; }
QToolButton:pressed { background: %active%; }
QToolButton:checked { background: %active%; color: %text1%; }
QToolButton:focus { border: 2px solid %text1%; padding: 4px; }
QToolButton:disabled { background: transparent; }

QLineEdit, QAbstractSpinBox, QComboBox { background: %bg%; color: %text1%; border: 1px solid %borderIn%;
    border-radius: %rControl%px; padding: 0 10px; min-height: %ctlInner%px;
    selection-background-color: %selection%; selection-color: %selectionText%; }
QLineEdit:hover, QAbstractSpinBox:hover, QComboBox:hover { border-color: %text5%; }
QLineEdit:focus, QAbstractSpinBox:focus, QComboBox:focus, QComboBox:on { border-color: %text1%; }
QLineEdit:disabled, QAbstractSpinBox:disabled, QComboBox:disabled { color: %text6%; border-color: %borderSub%; }
QLineEdit[ybzInvalid="true"] { border-color: %error%; }
QComboBox { padding-right: 4px; }
QAbstractSpinBox { max-height: %ctlInner%px; }
QComboBox::drop-down { border: none; width: 28px; }
QComboBox::down-arrow { image: url(%imgDown%); width: 10px; height: 10px; }
QComboBox::down-arrow:disabled { image: url(%imgDownOff%); }
QComboBox QAbstractItemView { background: %surface1%; color: %text1%; border: 1px solid %border%;
    selection-background-color: %active%; selection-color: %text1%; outline: 0; padding: 4px; }
QAbstractSpinBox::up-button, QAbstractSpinBox::down-button { width: 24px; border: none; background: transparent; }
QAbstractSpinBox::up-button { subcontrol-origin: border; subcontrol-position: top right; height: 15px; }
QAbstractSpinBox::down-button { subcontrol-origin: border; subcontrol-position: bottom right; height: 15px; }
QAbstractSpinBox::up-arrow { image: url(%imgUp%); width: 10px; height: 10px; }
QAbstractSpinBox::down-arrow { image: url(%imgDown%); width: 10px; height: 10px; }
QAbstractSpinBox::up-arrow:disabled, QAbstractSpinBox::up-arrow:off { image: url(%imgUpOff%); }
QAbstractSpinBox::down-arrow:disabled, QAbstractSpinBox::down-arrow:off { image: url(%imgDownOff%); }

QCheckBox, QRadioButton { color: %text1%; spacing: 8px; background: transparent; }
QCheckBox:disabled, QRadioButton:disabled { color: %text6%; }
/* Check boxes and radios: the muted edge (contrast exception E4), the primary ink when on. */
QCheckBox::indicator, QAbstractItemView::indicator { width: 14px; height: 14px; border: 1px solid %text4%;
    border-radius: 4px; background: %bg%; }
QRadioButton::indicator { width: 14px; height: 14px; border: 1px solid %text4%; border-radius: 8px; background: %bg%; }
QCheckBox::indicator:hover, QRadioButton::indicator:hover { border-color: %text1%; }
QCheckBox:focus { color: %text1%; }
QCheckBox::indicator:focus, QRadioButton::indicator:focus { border: 2px solid %text1%; width: 12px; height: 12px; }
QCheckBox::indicator:checked, QAbstractItemView::indicator:checked { background: %text1%; border: 1px solid %text1%;
    width: 14px; height: 14px; image: url(%imgCheck%); }
QRadioButton::indicator:checked { background: %bg%; border: 5px solid %text1%; width: 6px; height: 6px; }
QCheckBox::indicator:disabled, QRadioButton::indicator:disabled { border-color: %text6%; }
QCheckBox::indicator:checked:disabled, QAbstractItemView::indicator:checked:disabled { background: %text6%; border-color: %text6%; }
QRadioButton::indicator:checked:disabled { border-color: %text6%; }

QListView, QListWidget, QTableView, QTableWidget, QTreeView { background: %bg%; color: %text1%;
    border: 1px solid %borderSub%; border-radius: %rControl%px; outline: 0; gridline-color: %borderSub%;
    selection-background-color: %active%; selection-color: %text1%; }
QListView::item { padding: 6px 8px; border-radius: %rChip%px; }
QListView::item:hover, QTreeView::item:hover { background: %hover%; }
QListView::item:selected, QTableView::item:selected, QTreeView::item:selected { background: %active%; color: %text1%; }
QTableView::item { padding: 0 9px; border: none; border-bottom: 1px solid %borderSub%; }
QTableView::item:hover { background: %hover%; }
QHeaderView { background: transparent; border: none; }
QHeaderView::section { background: %bg%; color: %text4%; border: none; border-bottom: 1px solid %borderSub%;
    padding: 8px 12px; }
QTableCornerButton::section { background: %bg%; border: none; }

QListWidget#ybzSidebar { background: %surface1%; border: none; border-radius: 0; padding: 0 8px 8px 8px; }
QListWidget#ybzSidebar::item { color: %text4%; padding: 0 8px; min-height: %navItem%px;
    border-radius: %rTab%px; margin-bottom: 2px; }
QListWidget#ybzSidebar::item:hover { background: %hover%; color: %text2%; }
QListWidget#ybzSidebar::item:selected { background: %active%; color: %text1%; }
QWidget#ybzSidebarPane { background: %surface1%; border-right: 1px solid %border%; }

QScrollArea, QScrollArea > QWidget > QWidget, QStackedWidget { background: transparent; }
QFrame#ybzFooter { background: %surface2%; border: none; border-top: 1px solid %borderSub%; }
QFrame#ybzDivider { background: %borderSub%; border: none; max-height: 1px; min-height: 1px; }

QScrollBar:vertical { background: transparent; width: 10px; margin: 2px; }
QScrollBar:horizontal { background: transparent; height: 10px; margin: 2px; }
QScrollBar::handle:vertical { background: %borderIn%; border-radius: 3px; min-height: 24px; }
QScrollBar::handle:horizontal { background: %borderIn%; border-radius: 3px; min-width: 24px; }
QScrollBar::handle:hover { background: %text5%; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; border: none; background: none; }
QScrollBar::add-page, QScrollBar::sub-page { background: none; }

QSlider { background: transparent; }
QSlider::groove:horizontal { height: 3px; border-radius: 1px; background: %track%; }
QSlider::sub-page:horizontal { height: 3px; border-radius: 1px; background: %text1%; }
QSlider::add-page:horizontal { height: 3px; border-radius: 1px; background: %track%; }
QSlider::handle:horizontal { width: 11px; height: 11px; margin: -4px 0; border-radius: 5px; background: %text1%; }
QSlider::groove:vertical { width: 3px; border-radius: 1px; background: %track%; }
QSlider::add-page:vertical { width: 3px; border-radius: 1px; background: %text1%; }
QSlider::sub-page:vertical { width: 3px; border-radius: 1px; background: %track%; }
QSlider::handle:vertical { width: 11px; height: 11px; margin: 0 -4px; border-radius: 5px; background: %text1%; }
QSlider::sub-page:horizontal:disabled, QSlider::add-page:vertical:disabled, QSlider::handle:disabled { background: %text6%; }

QProgressBar { background: %surface1%; border: 1px solid %borderSub%; border-radius: 3px; max-height: 6px;
    text-align: center; color: transparent; }
QProgressBar::chunk { background: %text1%; border-radius: 3px; }

QGroupBox { border: 1px solid %borderSub%; border-radius: %rCard%px; margin-top: 20px; padding: 16px 12px 12px; }
QGroupBox::title { subcontrol-origin: margin; left: 12px; color: %text4%; }

QTabWidget::pane { border: 1px solid %borderSub%; border-radius: %rControl%px; }
QTabBar::tab { background: transparent; color: %text4%; padding: 6px 12px; border-radius: %rTab%px; }
QTabBar::tab:hover { color: %text2%; }
QTabBar::tab:selected { background: %active%; color: %text1%; }
)");

    // Slider tracks: never the played ink, also where high contrast sets every edge to it.
    const std::uint32_t trackEdge = t.dark ? t.text6 : t.borderIn;
    const std::pair<const char*, QString> values[] = {
        {"%imgCheckInk%", markImage(Mark::Check, t.text1, 14, 1.5)},
        {"%imgCheck%", markImage(Mark::Check, t.btnText, 14, 1.5)},
        {"%imgDownOff%", markImage(Mark::Down, t.text6, 10, 1.5)},
        {"%imgDown%", markImage(Mark::Down, t.text4, 10, 1.5)},
        {"%imgUpOff%", markImage(Mark::Up, t.text6, 10, 1.5)},
        {"%imgUp%", markImage(Mark::Up, t.text4, 10, 1.5)},
        {"%imgRight%", markImage(Mark::Right, t.text4, 10, 1.5)},
        {"%bg%", hex(t.bg)},
        {"%surface1%", hex(t.surface1)},
        {"%surface2%", hex(t.surface2)},
        {"%borderSub%", hex(t.borderSub)},
        {"%borderIn%", hex(t.borderIn)},
        {"%border%", hex(t.border)},
        {"%hover%", hex(t.hover)},
        {"%active%", hex(t.active)},
        {"%text1%", hex(t.text1)},
        {"%text2%", hex(t.text2)},
        {"%text4%", hex(t.text4)},
        {"%text5%", hex(t.text5)},
        {"%text6%", hex(t.text6)},
        {"%btnBg%", hex(t.btnBg)},
        {"%btnText%", hex(t.btnText)},
        {"%btnHover%", hex(t.btnHover)},
        {"%btnPressed%", hex(t.btnPressed)},
        {"%errorText%", hex(t.errorText)},
        {"%error%", hex(t.error)},
        {"%selectionText%", hex(t.selectionText)},
        {"%selection%", hex(t.selection)},
        // Primary button focus: QSS has no outline-offset, so the ring is drawn inside the button
        // in the ghost grey, which reads on the white (dark) and near-black (light) fill.
        {"%focusGap%", hex(t.text5)},
        // Slider track: the input edge grey, lifted one step in dark so the empty part of a
        // track stays visible on the chrome surface.
        {"%track%", hex(trackEdge == t.text1 ? t.text6 : trackEdge)},
        {"%rChip%", QString::number(ybz::radius::chip)},
        {"%rTab%", QString::number(ybz::radius::tab)},
        {"%rControl%", QString::number(ybz::radius::control)},
        {"%rCard%", QString::number(ybz::radius::card)},
        // Outer height = min-height + 2 x 1 px border, so controls are size::controlSm tall.
        {"%ctlInner%", QString::number(ybz::size::controlSm - 2 * ybz::size::borderHairline)},
        {"%navItem%", QString::number(ybz::size::controlSm)},
    };
    for (const auto& [key, value] : values) qss.replace(QLatin1String(key), value);
    return qss;
}

QFont systemUiFont() {
#if defined(Q_OS_WIN)
    // Segoe UI Variable (Windows 11) or Segoe UI: both ship with Windows, nothing is bundled.
    QFont font = QApplication::font();
    const QStringList families = QFontDatabase::families();
    for (const QString& f : {QStringLiteral("Segoe UI Variable Text"), QStringLiteral("Segoe UI Variable"),
                             QStringLiteral("Segoe UI")}) {
        if (families.contains(f)) {
            font.setFamily(f);
            break;
        }
    }
#else
    // macOS: .AppleSystemUIFont (SF Pro with optical sizes); Linux: the desktop's configured font.
    QFont font = QFontDatabase::systemFont(QFontDatabase::GeneralFont);
#endif
    font.setStyleStrategy(QFont::StyleStrategy(QFont::PreferAntialias | QFont::NoSubpixelAntialias));
    // Tabular figures everywhere: time readouts, counts and table values do not jitter as they update.
    font.setFeature(QFont::Tag("tnum"), 1);
    return font;
}

// --- Typesetter: the font treatments QSS cannot express (docs/platforms/qt.md "_Typesetter").

struct TextRole {
    const char* name;
    int px;
    int weight;
    double trackingEm;
    bool uppercase;
};

constexpr TextRole kTextRoles[] = {
    {"title", ybz::type::title, ybz::type::weightSemibold, ybz::type::trackingUi, false},
    {"heading", ybz::type::heading, ybz::type::weightBold, ybz::type::trackingHeadline, false},
    {"label", ybz::type::label, ybz::type::weightMedium, ybz::type::trackingLabel, true},
    {"help", ybz::type::caption, ybz::type::weightRegular, 0.0, false},
    {"status", ybz::type::caption, ybz::type::weightRegular, 0.0, false},
    {"error", ybz::type::caption, ybz::type::weightRegular, 0.0, false},
    {"count", ybz::type::caption, ybz::type::weightRegular, 0.0, false},
    {"time", ybz::type::caption, ybz::type::weightMedium, 0.0, false},
};

QFont roleFont(const TextRole& role) {
    QFont font = QApplication::font();
    font.setPixelSize(role.px);
    font.setWeight(static_cast<QFont::Weight>(role.weight));
    if (role.trackingEm != 0.0) font.setLetterSpacing(QFont::AbsoluteSpacing, role.trackingEm * role.px);
    if (role.uppercase) font.setCapitalization(QFont::AllUppercase);
    return font;
}

// Label roles and table headers: the type role's font. Returns false for other widgets.
bool typesetFont(QWidget* w) {
    if (auto* label = qobject_cast<QLabel*>(w)) {
        const QVariant value = label->property("ybzRole");
        if (!value.isValid()) return false;
        const QByteArray name = value.toString().toLatin1();
        for (const TextRole& role : kTextRoles) {
            if (name == role.name) {
                label->setFont(roleFont(role));
                return true;
            }
        }
        label->setFont(QFont());  // no type role (any more): inherit again
        return true;
    }
    if (auto* header = qobject_cast<QHeaderView*>(w)) {
        // Table headers are uppercase micro-labels (ybz_tokens.py TEXT_STYLES "header").
        const QFont font = roleFont({"header", ybz::type::label, ybz::type::weightMedium, ybz::type::trackingLabel, true});
        header->setFont(font);
        header->viewport()->setFont(font);  // sections paint on the viewport, which the stylesheet gave its own font
        return true;
    }
    return false;
}

[[nodiscard]] bool isFontTarget(const QWidget* w) {
    return (qobject_cast<const QLabel*>(w) != nullptr && w->property("ybzRole").isValid()) ||
           qobject_cast<const QHeaderView*>(w) != nullptr;
}

// Buttons, before the style polishes them: the variant property and the focus policy.
void prepareButton(QWidget* w) {
    if (auto* button = qobject_cast<QPushButton*>(w)) {
        // The one primary action per context: a dialog's accept button or a message box default.
        if (!button->property("ybzVariant").isValid()) {
            const auto* box = qobject_cast<const QDialogButtonBox*>(button->parentWidget());
            const QDialogButtonBox::ButtonRole role = box != nullptr ? box->buttonRole(button) : QDialogButtonBox::InvalidRole;
            if (role == QDialogButtonBox::AcceptRole || role == QDialogButtonBox::YesRole || button->isDefault()) {
                button->setProperty("ybzVariant", QStringLiteral("primary"));
            }
        }
    }
    // A mouse click does not leave a focus ring behind; Tab still reaches every button.
    if ((qobject_cast<QPushButton*>(w) != nullptr || qobject_cast<QToolButton*>(w) != nullptr) &&
        w->focusPolicy() == Qt::StrongFocus) {
        w->setFocusPolicy(Qt::TabFocus);
    }
}

// Application-wide event filter. The stylesheet re-resolves a widget's font whenever it polishes
// it (first show, a theme change, repolish()), so role fonts are applied right after the widget
// has handled those events, never before.
class Typesetter final : public QObject {
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        if (state().native || !watched->isWidgetType()) return false;
        auto* w = static_cast<QWidget*>(watched);
        const QEvent::Type type = event->type();
        if (type == QEvent::Polish) prepareButton(w);
        if (type == QEvent::DynamicPropertyChange) {
            if (static_cast<QDynamicPropertyChangeEvent*>(event)->propertyName() == "ybzRole") typesetFont(w);
            return false;
        }
        if ((type == QEvent::Polish || type == QEvent::StyleChange || type == QEvent::ApplicationFontChange) &&
            isFontTarget(w)) {
            watched->event(event);  // the widget and the stylesheet first
            typesetFont(w);
            return true;
        }
        return false;
    }
};

void installTypesetter(QApplication& app) {
    static Typesetter* typesetter = nullptr;
    if (typesetter != nullptr) return;
    typesetter = new Typesetter(&app);
    app.installEventFilter(typesetter);
}

bool osPrefersReducedMotion() {
#if defined(Q_OS_MACOS)
    // System Settings > Accessibility > Display > Reduce motion (domain com.apple.universalaccess).
    const QSettings access(QStringLiteral("apple.com"), QStringLiteral("universalaccess"));
    return access.value(QStringLiteral("reduceMotion"), false).toBool();
#elif defined(Q_OS_WIN)
    // Qt reads SPI_GETUIEFFECTS into the UI_General effect flag.
    return !QApplication::isEffectEnabled(Qt::UI_General);
#else
    return false;
#endif
}

}  // namespace

bool applyTheme(QApplication& app, const QString& mode) {
    QApplication::setFont(systemUiFont());
    installTypesetter(app);
    state().reducedMotion = osPrefersReducedMotion();

    const bool systemDark = QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark;
    const bool dark = mode == QLatin1String("dark") || (mode != QLatin1String("light") && systemDark);
    const bool contrast = platform::highContrastEnabled();

#ifdef Q_OS_WIN
    if (contrast) {
        // Accessibility first: keep the native style and the user's high-contrast colours.
        if (QStyle* native = QStyleFactory::create(QStringLiteral("windows11"))) {
            QApplication::setStyle(native);
            QApplication::setPalette(QApplication::style()->standardPalette());
            app.setStyleSheet(QString());
            state().native = true;
            return QApplication::palette().color(QPalette::Window).lightness() < 128;
        }
    }
#endif

    const ybz::Palette& tokens = contrast ? (dark ? ybz::kHighContrastDark : ybz::kHighContrastLight)
                                          : (dark ? ybz::kDark : ybz::kLight);
    state().palette = &tokens;
    state().native = false;
    QApplication::setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    QApplication::setPalette(buildPalette(tokens));
    app.setStyleSheet(buildStyleSheet(tokens));
    return dark;
}

const ybz::Palette& currentPalette() {
    return *state().palette;
}

bool nativeContrastActive() {
    return state().native;
}

bool reducedMotion() {
    return state().reducedMotion;
}

int motionMs(int tokenMs) {
    return state().reducedMotion ? 0 : tokenMs;
}

QWidget* dialogFooter(QDialogButtonBox* buttons, QWidget* parent) {
    auto* footer = new QFrame(parent);
    footer->setObjectName(QStringLiteral("ybzFooter"));
    auto* row = new QHBoxLayout(footer);
    row->setContentsMargins(ybz::space::s6, ybz::space::s4, ybz::space::s6, ybz::space::s4);
    buttons->setParent(footer);
    row->addWidget(buttons);
    return footer;
}

void repolish(QWidget* widget) {
    if (widget == nullptr) return;
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
    if (!state().native) typesetFont(widget);  // polish re-resolved the font from the stylesheet
    widget->update();
}

}  // namespace yp::ui
