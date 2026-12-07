#include "ui/WelcomeView.h"

#include "ui/Theme.h"
#include "ui/YbzTokens.h"

#include <QAbstractButton>
#include <QApplication>
#include <QDir>
#include <QDragEnterEvent>
#include <QFocusEvent>
#include <QFileInfo>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QKeySequence>
#include <QMimeData>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <QVariantAnimation>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cmath>
#include <functional>
#include <numbers>
#include <utility>
#include <vector>

namespace yp::ui {

namespace {

// ------------------------------------------------------------------ colours

QColor rgb(std::uint32_t v) {
    return QColor::fromRgb(static_cast<int>((v >> 16) & 0xff), static_cast<int>((v >> 8) & 0xff),
                           static_cast<int>(v & 0xff));
}

QColor rgb(const QColor& c) { return c; }

// The colours the welcome page paints with: the YBZ tokens, or under Windows high contrast the
// user's system colours from the widget palette (tokens must not be used then, ui/Theme.h).
struct Ink {
    QColor bg, text1, text2, text3, text4, text5, text6, borderIn, hover, active;
};

Ink inkFor(const QWidget* w) {
    if (nativeContrastActive()) {
        const QPalette& pal = w->palette();
        const QColor text = pal.color(QPalette::WindowText);
        const QColor ground = pal.color(QPalette::Window);
        const QColor muted = pal.color(QPalette::Disabled, QPalette::WindowText);
        return {.bg = ground, .text1 = text, .text2 = text, .text3 = text, .text4 = text, .text5 = text,
                .text6 = muted, .borderIn = text, .hover = pal.color(QPalette::Highlight),
                .active = pal.color(QPalette::Highlight)};
    }
    const ybz::Palette& t = currentPalette();
    return {.bg = rgb(t.bg), .text1 = rgb(t.text1), .text2 = rgb(t.text2), .text3 = rgb(t.text3),
            .text4 = rgb(t.text4), .text5 = rgb(t.text5), .text6 = rgb(t.text6), .borderIn = rgb(t.borderIn),
            .hover = rgb(t.hover), .active = rgb(t.active)};
}

// `ink` over `ground`, `amount` of the way to the ground (0 = ink, 1 = ground).
QColor towards(const QColor& ink, const QColor& ground, double amount) {
    const auto mix = [amount](int a, int b) { return static_cast<int>(std::lround(a + (b - a) * amount)); };
    return QColor::fromRgb(mix(ink.red(), ground.red()), mix(ink.green(), ground.green()),
                           mix(ink.blue(), ground.blue()));
}

QFont uiFont(int pixelSize, QFont::Weight weight, double trackingEm = 0.0) {
    QFont f = QApplication::font();
    f.setPixelSize(pixelSize);
    f.setWeight(weight);
    if (trackingEm != 0.0) f.setLetterSpacing(QFont::AbsoluteSpacing, trackingEm * pixelSize);
    f.setStyleStrategy(QFont::PreferAntialias);
    return f;
}

constexpr int kLabelHeight = 28;

bool isActivationKey(const QKeyEvent* e) {
    return (e->modifiers() & ~Qt::KeypadModifier) == Qt::NoModifier &&
           (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter || e->key() == Qt::Key_Space);
}  // the "Recent" micro-label row

// ------------------------------------------------------------------ the mark
//
// Same geometry as scripts/make_icon.py (keep the numbers identical): a play triangle cut into three
// facets by an upright "Y". Coordinates are fractions of the icon tile.

constexpr double kMarkHeight = 0.60;
constexpr double kMarkRatio = 0.92;
constexpr double kMarkShift = 0.06;
constexpr double kMarkCorner = 0.065;
constexpr double kJunctionX = 0.05;
constexpr double kJunctionY = -0.04;
constexpr double kSeam = 0.042;
constexpr double kArmTilt = 10.0;  // degrees
// Facet tones as a distance from the ink towards the ground: top, right (apex), left.
constexpr std::array<double, 3> kFacetTone{0.0, 0.16, 0.46};

using Polygon = std::vector<QPointF>;

QPointF unit(QPointF v) {
    const double length = std::hypot(v.x(), v.y());
    return v / length;
}

Polygon roundedTriangle(const std::array<QPointF, 3>& pts, double radius) {
    constexpr int kSteps = 24;
    Polygon out;
    for (std::size_t i = 0; i < pts.size(); ++i) {
        const QPointF p0 = pts[(i + pts.size() - 1) % pts.size()];
        const QPointF p1 = pts[i];
        const QPointF p2 = pts[(i + 1) % pts.size()];
        const QPointF u1 = unit(p0 - p1);
        const QPointF u2 = unit(p2 - p1);
        const double angle = std::acos(std::clamp(QPointF::dotProduct(u1, u2), -1.0, 1.0));
        const double t = radius / std::tan(angle / 2);
        const QPointF a = p1 + u1 * t;
        const QPointF b = p1 + u2 * t;
        const QPointF centre = p1 + unit(u1 + u2) * (radius / std::sin(angle / 2));
        const double a0 = std::atan2(a.y() - centre.y(), a.x() - centre.x());
        const double a1 = std::atan2(b.y() - centre.y(), b.x() - centre.x());
        constexpr double kPi = std::numbers::pi;
        const double sweep = std::fmod(a1 - a0 + 3 * kPi, 2 * kPi) - kPi;
        for (int k = 0; k <= kSteps; ++k) {
            const double th = a0 + sweep * k / kSteps;
            out.emplace_back(centre.x() + radius * std::cos(th), centre.y() + radius * std::sin(th));
        }
    }
    return out;
}

// Sutherland-Hodgman: the part of `poly` on the clockwise side (screen coordinates) of the line a->b.
Polygon clipped(const Polygon& poly, QPointF a, QPointF b) {
    const auto inside = [a, b](QPointF p) {
        return (b.x() - a.x()) * (p.y() - a.y()) - (b.y() - a.y()) * (p.x() - a.x()) >= 0;
    };
    const auto cross = [a, b](QPointF p, QPointF q) {
        const double den = (p.x() - q.x()) * (a.y() - b.y()) - (p.y() - q.y()) * (a.x() - b.x());
        const double t = ((p.x() - a.x()) * (a.y() - b.y()) - (p.y() - a.y()) * (a.x() - b.x())) / den;
        return p + (q - p) * t;
    };
    Polygon out;
    for (std::size_t i = 0; i < poly.size(); ++i) {
        const QPointF cur = poly[i];
        const QPointF prev = poly[(i + poly.size() - 1) % poly.size()];
        if (inside(cur)) {
            if (!inside(prev)) out.push_back(cross(prev, cur));
            out.push_back(cur);
        } else if (inside(prev)) {
            out.push_back(cross(prev, cur));
        }
    }
    return out;
}

// The three facets (top, right, left) in tile fractions.
const std::array<Polygon, 3>& markFacets() {
    static const std::array<Polygon, 3> facets = [] {
        const double h = kMarkHeight;
        const double w = h * kMarkRatio;
        const double cx = 0.5 + w * kMarkShift;
        const double left = cx - w / 2;
        const double right = cx + w / 2;
        const std::array<QPointF, 3> pts{QPointF(left, 0.5 - h / 2), QPointF(right, 0.5), QPointF(left, 0.5 + h / 2)};
        const QPointF g((2 * left + right) / 3 + kJunctionX, 0.5 + kJunctionY);
        const Polygon body = roundedTriangle(pts, kMarkCorner);
        const QPointF corner = unit(pts[0] - g);
        const double tilt = std::atan2(-corner.x(), -corner.y()) + kArmTilt * std::numbers::pi / 180.0;
        const QPointF upLeft(-std::sin(tilt), -std::cos(tilt));
        const QPointF upRight(-upLeft.x(), upLeft.y());
        const QPointF down(0.0, 1.0);
        const double half = kSeam / 2;
        const auto side = [g, half](QPointF dir, double sign) {
            const QPointF n(-dir.y() * sign, dir.x() * sign);
            const QPointF o = g + n * half;
            return std::pair{o, o + dir};
        };
        const auto wedge = [&](QPointF a, QPointF b) {
            const auto [a0, a1] = side(a, 1.0);
            const auto [b0, b1] = side(b, -1.0);
            return clipped(clipped(body, a0, a1), b1, b0);
        };
        return std::array<Polygon, 3>{wedge(upLeft, upRight), wedge(upRight, down), wedge(down, upLeft)};
    }();
    return facets;
}

// Paints the mark in `tile` (the square the tile fractions refer to). `light` turns the lit facet
// from the top (0) to the apex (1) to the back (2); fractional values blend between neighbours.
void paintMark(QPainter& p, const QRectF& tile, const QColor& ink, const QColor& ground, double light) {
    const int step = static_cast<int>(std::floor(light));
    const double t = light - step;
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    const auto& facets = markFacets();
    for (std::size_t i = 0; i < facets.size(); ++i) {
        const auto toneAt = [i](int s) {
            const int idx = static_cast<int>((static_cast<int>(i) - s % 3 + 6) % 3);
            return kFacetTone.at(static_cast<std::size_t>(idx));
        };
        const double tone = toneAt(step) * (1 - t) + toneAt(step + 1) * t;
        QPolygonF poly;
        poly.reserve(static_cast<qsizetype>(facets[i].size()));
        for (const QPointF& pt : facets[i]) {
            poly << QPointF(tile.left() + pt.x() * tile.width(), tile.top() + pt.y() * tile.height());
        }
        p.setBrush(towards(ink, ground, tone));
        p.drawPolygon(poly);
    }
    p.restore();
}

}  // namespace

// ------------------------------------------------------------------ parts

// Mark, wordmark and tagline.
class WelcomeHero : public QWidget {
public:
    WelcomeHero(QString tagline, QWidget* parent) : QWidget(parent), tagline_(std::move(tagline)) {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setFixedHeight(kMarkBox + 20 + 48 + 6 + 22 + ybz::space::s10);  // includes the gap below
    }
    void setLight(double light) {
        light_ = light;
        update();
    }

protected:
    void paintEvent(QPaintEvent* /*event*/) override {
        const Ink t = inkFor(this);
        QPainter p(this);
        p.setRenderHint(QPainter::TextAntialiasing);
        const double cx = width() / 2.0;
        // The tile square is larger than the triangle; the triangle is 60% of it.
        const double tile = kMarkBox / kMarkHeight;
        paintMark(p, QRectF(cx - tile / 2 - kMarkBox * 0.04, kMarkBox / 2.0 - tile / 2, tile, tile), rgb(t.text1),
                  rgb(t.bg), light_);
        int y = kMarkBox + 20;
        p.setFont(uiFont(40, QFont::Bold, -0.03));
        p.setPen(rgb(t.text1));
        p.drawText(QRect(0, y, width(), 48), Qt::AlignHCenter | Qt::AlignVCenter, QStringLiteral("Y-Player"));
        y += 48 + 6;
        p.setFont(uiFont(15, QFont::Normal));
        p.setPen(rgb(t.text3));
        p.drawText(QRect(0, y, width(), 22), Qt::AlignHCenter | Qt::AlignVCenter, tagline_);
    }

private:
    static constexpr int kMarkBox = 92;  // triangle height in px
    QString tagline_;
    double light_ = 0.0;
};

// Dashed drop zone with the Open button; Enter or Space also opens.
class WelcomeDropZone : public QWidget {
public:
    WelcomeDropZone(QString title, QPushButton* open, QWidget* parent)
        : QWidget(parent), title_(std::move(title)), open_(open) {
        setFocusPolicy(Qt::StrongFocus);
        setAttribute(Qt::WA_Hover);
        setFixedHeight(212);
        open_->setParent(this);
    }
    void setDetail(const QString& detail) {
        detail_ = detail;
        update();
    }
    void setActive(bool active) {
        if (active_ == active) return;
        active_ = active;
        update();
    }
    std::function<void()> onActivate;

protected:
    void resizeEvent(QResizeEvent* /*event*/) override {
        const QSize hint = open_->sizeHint().expandedTo(QSize(112, ybz::size::control));
        open_->setGeometry((width() - hint.width()) / 2, height() - 40 - hint.height(), hint.width(), hint.height());
    }
    bool event(QEvent* event) override {
        // Space and Enter are window shortcuts (play/pause, fullscreen): claim them while focused.
        if (event->type() == QEvent::ShortcutOverride && isActivationKey(static_cast<QKeyEvent*>(event))) {
            event->accept();
            return true;
        }
        return QWidget::event(event);
    }
    void focusInEvent(QFocusEvent* event) override {
        // Focus-visible: the ring shows for keyboard focus only, not after a click.
        keyboardFocus_ = event->reason() == Qt::TabFocusReason || event->reason() == Qt::BacktabFocusReason;
        QWidget::focusInEvent(event);
        update();
    }
    void focusOutEvent(QFocusEvent* event) override {
        keyboardFocus_ = false;
        QWidget::focusOutEvent(event);
        update();
    }
    void keyPressEvent(QKeyEvent* event) override {
        if (isActivationKey(event) && onActivate) {
            onActivate();
            return;
        }
        QWidget::keyPressEvent(event);
    }
    void paintEvent(QPaintEvent* /*event*/) override {
        const Ink t = inkFor(this);
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const bool focus = hasFocus() && keyboardFocus_;
        const double inset = focus ? 1.0 : 0.5;
        const QRectF r = QRectF(rect()).adjusted(inset, inset, -inset, -inset);
        QPen pen(rgb(active_ ? t.text1 : underMouse() ? t.text4 : t.borderIn));
        pen.setWidthF(focus ? ybz::size::borderFocus : ybz::size::borderHairline);
        if (focus) pen.setColor(rgb(t.text1));
        if (!active_ && !focus) pen.setDashPattern({5.0, 4.0});
        p.setPen(pen);
        p.setBrush(active_ ? rgb(t.active) : rgb(t.bg));
        p.drawRoundedRect(r, ybz::radius::card, ybz::radius::card);

        p.setPen(rgb(t.text1));
        p.setFont(uiFont(ybz::type::title + 1, QFont::DemiBold, -0.01));
        p.drawText(QRect(16, 44, width() - 32, 24), Qt::AlignHCenter | Qt::AlignVCenter, title_);
        p.setPen(rgb(t.text4));
        p.setFont(uiFont(ybz::type::body, QFont::Normal));
        p.drawText(QRect(16, 72, width() - 32, 20), Qt::AlignHCenter | Qt::AlignVCenter, detail_);
    }

private:
    QString title_;
    QString detail_;
    QPushButton* open_;
    bool active_ = false;
    bool keyboardFocus_ = false;
};

namespace {

// One recent file: name on the left, its folder on the right.
class RecentRow : public QAbstractButton {
public:
    RecentRow(const QString& path, const QString& accessible, QWidget* parent) : QAbstractButton(parent) {
        const QFileInfo info(path);
        name_ = info.fileName();
        folder_ = info.absolutePath();
        const QString home = QDir::homePath();
        if (folder_ == home || folder_.startsWith(home + QLatin1Char('/'))) {
            folder_ = QLatin1Char('~') + folder_.mid(home.size());
        }
        folder_ = QDir::toNativeSeparators(folder_);
        exists_ = info.exists();
        setText(name_);
        setAccessibleName(accessible.arg(name_));
        setToolTip(QDir::toNativeSeparators(path));
        setCursor(Qt::PointingHandCursor);
        setAttribute(Qt::WA_Hover);
        setFocusPolicy(Qt::StrongFocus);
        setFixedHeight(ybz::size::navItem);
    }
protected:
    bool event(QEvent* event) override {
        if (event->type() == QEvent::ShortcutOverride && isActivationKey(static_cast<QKeyEvent*>(event))) {
            event->accept();
            return true;
        }
        return QAbstractButton::event(event);
    }
    void keyPressEvent(QKeyEvent* event) override {
        if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
            click();
            return;
        }
        QAbstractButton::keyPressEvent(event);  // Space: press and release, as every button
    }
    void focusInEvent(QFocusEvent* event) override {
        keyboardFocus_ = event->reason() == Qt::TabFocusReason || event->reason() == Qt::BacktabFocusReason;
        QAbstractButton::focusInEvent(event);
    }
    void focusOutEvent(QFocusEvent* event) override {
        keyboardFocus_ = false;
        QAbstractButton::focusOutEvent(event);
    }
    void paintEvent(QPaintEvent* /*event*/) override {
        const Ink t = inkFor(this);
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const bool hot = underMouse() || isDown();
        const bool ring = hasFocus() && keyboardFocus_;
        if (hot || ring) {
            p.setPen(ring ? QPen(rgb(t.text1), ybz::size::borderFocus) : Qt::NoPen);
            p.setBrush(rgb(isDown() ? t.active : hot ? t.hover : t.bg));
            p.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), ybz::radius::tab, ybz::radius::tab);
        }
        const int pad = ybz::space::s3;
        const QFont nameFont = uiFont(ybz::type::value, QFont::Medium);
        const QFont folderFont = uiFont(ybz::type::caption, QFont::Normal);
        const int folderMax = width() * 2 / 5;
        const QString folder = QFontMetrics(folderFont).elidedText(folder_, Qt::ElideMiddle, folderMax);
        const int folderWidth = QFontMetrics(folderFont).horizontalAdvance(folder);
        const int nameMax = width() - 2 * pad - folderWidth - ybz::space::s4;
        const QString name = QFontMetrics(nameFont).elidedText(name_, Qt::ElideMiddle, nameMax);
        p.setFont(nameFont);
        p.setPen(rgb(!exists_ ? t.text6 : hot ? t.text1 : t.text2));
        p.drawText(QRect(pad, 0, nameMax, height()), Qt::AlignLeft | Qt::AlignVCenter, name);
        p.setFont(folderFont);
        p.setPen(rgb(exists_ ? t.text5 : t.text6));
        p.drawText(QRect(width() - pad - folderWidth, 0, folderWidth, height()), Qt::AlignRight | Qt::AlignVCenter,
                   folder);
    }

private:
    QString name_;
    QString folder_;
    bool exists_ = true;
    bool keyboardFocus_ = false;
};

// "RECENT": a YBZ micro-label (11 px, +0.12 em, uppercase, muted).
class SectionLabel : public QWidget {
public:
    SectionLabel(QString text, QWidget* parent) : QWidget(parent), text_(std::move(text)) {
        setFixedHeight(kLabelHeight);
        setAccessibleName(text_);
    }

protected:
    void paintEvent(QPaintEvent* /*event*/) override {
        QPainter p(this);
        QFont f = uiFont(ybz::type::label, QFont::DemiBold, 0.12);
        f.setCapitalization(QFont::AllUppercase);
        p.setFont(f);
        p.setPen(inkFor(this).text4);
        p.drawText(rect().adjusted(ybz::space::s3, 0, 0, 0), Qt::AlignLeft | Qt::AlignVCenter, text_);
    }

private:
    QString text_;
};

constexpr int kColumnWidth = 520;
constexpr int kRecentMax = 5;
constexpr int kIdleMs = 7000;  // the light moves to the next facet this often

QStringList localFiles(const QMimeData* mime) {
    QStringList paths;
    if (mime == nullptr) return paths;
    for (const QUrl& url : mime->urls()) {
        if (url.isLocalFile()) paths << url.toLocalFile();
    }
    return paths;
}

}  // namespace

// ------------------------------------------------------------------ WelcomeView

WelcomeView::WelcomeView(QWidget* parent) : QWidget(parent) {
    setAcceptDrops(true);
    setAccessibleName(tr("Welcome"));
    setMinimumSize(1, 1);  // fitToHeight() drops parts instead of growing the window

    auto* column = new QWidget(this);
    column->setMaximumWidth(kColumnWidth);
    auto* layout = new QVBoxLayout(column);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    hero_ = new WelcomeHero(tr("Every format. Nothing in the way."), column);
    layout->addWidget(hero_);

    auto* open = new QPushButton(tr("Open…"));
    open->setProperty("ybzVariant", QStringLiteral("primary"));  // the one primary action (Theme.cpp)
    open->setCursor(Qt::PointingHandCursor);
    open->setFocusPolicy(Qt::TabFocus);
    connect(open, &QPushButton::clicked, this, &WelcomeView::openRequested);
    zone_ = new WelcomeDropZone(tr("Drop a video or playlist"), open, column);
    zone_->setAccessibleName(tr("Open: drop a video or playlist"));
    zone_->onActivate = [this] { Q_EMIT openRequested(); };
    layout->addWidget(zone_);
    setOpenShortcut(QKeySequence(QKeySequence::Open));

    recentBox_ = new QWidget(column);
    recentLayout_ = new QVBoxLayout(recentBox_);
    recentLayout_->setContentsMargins(0, ybz::space::s8, 0, 0);
    recentLayout_->setSpacing(ybz::space::half);
    layout->addWidget(recentBox_);
    recentBox_->hide();

    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(ybz::space::s6, ybz::space::s6, ybz::space::s6, ybz::space::s6);
    outer->addStretch(3);
    auto* row = new QHBoxLayout;
    row->addStretch(1);
    row->addWidget(column, 100);
    row->addStretch(1);
    outer->addLayout(row);
    outer->addStretch(4);

    // The light on the mark moves to the next facet every few seconds (300 ms, the motion ceiling).
    idle_ = new QTimer(this);
    idle_->setInterval(kIdleMs);
    connect(idle_, &QTimer::timeout, this, &WelcomeView::stepLight);
    fade_ = new QVariantAnimation(this);
    fade_->setDuration(ybz::motion::layout);
    fade_->setEasingCurve(QEasingCurve::InOutCubic);
    connect(fade_, &QVariantAnimation::valueChanged, this,
            [this](const QVariant& v) { hero_->setLight(v.toDouble()); });
}

void WelcomeView::setRecentFiles(const QStringList& paths) {
    const QStringList top = paths.mid(0, kRecentMax);
    if (top == recent_) return;
    recent_ = top;
    rebuildRecent();
}

void WelcomeView::setOpenShortcut(const QKeySequence& shortcut) {
    zone_->setDetail(shortcut.isEmpty() ? tr("Video, audio, M3U and PLS")
                                        : tr("Video, audio, M3U and PLS · or press %1")
                                              .arg(shortcut.toString(QKeySequence::NativeText)));
}

void WelcomeView::rebuildRecent() {
    while (QLayoutItem* item = recentLayout_->takeAt(0)) {
        delete item->widget();
        delete item;
    }
    rows_.clear();
    if (recent_.isEmpty()) {
        fitToHeight();
        return;
    }
    recentLayout_->addWidget(new SectionLabel(tr("Recent"), recentBox_));
    const QString accessible = tr("Open %1");
    for (const QString& path : std::as_const(recent_)) {
        auto* row = new RecentRow(path, accessible, recentBox_);
        connect(row, &QAbstractButton::clicked, this, [this, path] { Q_EMIT recentFileRequested(path); });
        recentLayout_->addWidget(row);
        rows_ << row;
    }
    fitToHeight();
}

void WelcomeView::fitToHeight() {
    // Never force a minimum size on the window: in a short video area the recent rows go first,
    // then the mark and wordmark; the drop zone always stays.
    const QMargins m = contentsMargins() + layout()->contentsMargins();
    int avail = height() - m.top() - m.bottom();
    const bool heroFits = avail >= hero_->height() + zone_->height();
    hero_->setVisible(heroFits);
    avail -= zone_->height() + (heroFits ? hero_->height() : 0);
    const QMargins rm = recentLayout_->contentsMargins();
    avail -= rm.top() + kLabelHeight;
    const int rowStep = ybz::size::navItem + recentLayout_->spacing();
    const auto fit = static_cast<qsizetype>(avail < 0 ? 0 : (avail + recentLayout_->spacing()) / rowStep);
    for (qsizetype i = 0; i < rows_.size(); ++i) rows_.at(i)->setVisible(i < fit);
    recentBox_->setVisible(!rows_.isEmpty() && fit > 0);
}

void WelcomeView::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    fitToHeight();
}

void WelcomeView::updateMotion() {
    if (reducedMotion() || !isVisible()) {
        idle_->stop();
        fade_->stop();
        lightStep_ = 0;
        hero_->setLight(0.0);  // static: lit from the top
    } else if (!idle_->isActive()) {
        idle_->start();
    }
}

void WelcomeView::stepLight() {
    const int from = lightStep_ % 3;  // light 3 looks the same as light 0
    lightStep_ = from + 1;
    fade_->stop();
    fade_->setStartValue(static_cast<double>(from));
    fade_->setEndValue(static_cast<double>(lightStep_));
    fade_->start();
}

void WelcomeView::paintEvent(QPaintEvent* /*event*/) {
    QPainter p(this);
    p.fillRect(rect(), inkFor(this).bg);
}

void WelcomeView::changeEvent(QEvent* event) {
    // applyTheme() swaps the application palette and stylesheet: repaint from the new tokens.
    if (event->type() == QEvent::PaletteChange || event->type() == QEvent::StyleChange ||
        event->type() == QEvent::ApplicationPaletteChange) {
        update();
        for (QWidget* child : findChildren<QWidget*>()) child->update();
        if (event->type() != QEvent::PaletteChange) updateMotion();  // applyTheme re-reads reduced motion
    }
    QWidget::changeEvent(event);
}

void WelcomeView::showEvent(QShowEvent* event) {
    QWidget::showEvent(event);
    updateMotion();
}

void WelcomeView::hideEvent(QHideEvent* event) {
    QWidget::hideEvent(event);
    updateMotion();
}

void WelcomeView::dragEnterEvent(QDragEnterEvent* event) {
    if (!localFiles(event->mimeData()).isEmpty()) {
        zone_->setActive(true);  // instant, like a focused input (drop-zone.md)
        event->acceptProposedAction();
    }
}

void WelcomeView::dragLeaveEvent(QDragLeaveEvent* event) {
    zone_->setActive(false);
    QWidget::dragLeaveEvent(event);
}

void WelcomeView::dropEvent(QDropEvent* event) {
    zone_->setActive(false);
    const QStringList paths = localFiles(event->mimeData());
    if (paths.isEmpty()) return;
    event->acceptProposedAction();
    Q_EMIT filesDropped(paths);
}

}  // namespace yp::ui
