#include "ui/SeekSlider.h"

#include "ui/Theme.h"
#include "ui/YbzTokens.h"

#include <QEasingCurve>
#include <QEnterEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QVariantAnimation>

#include <algorithm>
#include <cmath>

namespace yp::ui {
namespace {

// Room left and right of the track for the playhead and its focus ring, so neither is clipped
// at the ends: half the playhead, a 2 px gap and the 2 px ring.
constexpr double kInset = ybz::track::playhead / 2.0 + ybz::size::borderFocus * 2.0;

QColor ink(std::uint32_t value) {
    return QColor::fromRgb(value);
}

// The empty part of a track. High-contrast palettes set the input edge to the ink itself, so fall
// back to the disabled grey there.
std::uint32_t trackInk(const ybz::Palette& t) {
    const std::uint32_t edge = t.dark ? t.text6 : t.borderIn;
    return edge == t.text1 ? t.text6 : edge;
}

}  // namespace

// ------------------------------------------------------------------ TrackSlider

TrackSlider::TrackSlider(QWidget* parent) : QSlider(Qt::Horizontal, parent) {
    setFocusPolicy(Qt::TabFocus);  // reachable with Tab; a click leaves the arrow keys to the window
    setMouseTracking(true);        // hover growth and the hover preview
    setAttribute(Qt::WA_Hover);
    emphasis_ = new QVariantAnimation(this);
    emphasis_->setStartValue(0.0);
    emphasis_->setEndValue(0.0);
    emphasis_->setEasingCurve(QEasingCurve::OutCubic);
    connect(emphasis_, &QVariantAnimation::valueChanged, this, [this] { update(); });
}

QSize TrackSlider::sizeHint() const {
    return {160, ybz::track::height};
}

QSize TrackSlider::minimumSizeHint() const {
    return {static_cast<int>(kInset * 2) + ybz::space::s8, ybz::track::height};
}

double TrackSlider::trackLeft() const {
    return kInset;
}

double TrackSlider::trackSpan() const {
    return std::max(1.0, width() - 2.0 * kInset);
}

double TrackSlider::xFor(int v) const {
    if (maximum() <= minimum()) return trackLeft();
    const double t = static_cast<double>(v - minimum()) / static_cast<double>(maximum() - minimum());
    return trackLeft() + std::clamp(t, 0.0, 1.0) * trackSpan();
}

int TrackSlider::valueAt(const QPointF& pos) const {
    if (maximum() <= minimum()) return minimum();
    const double t = std::clamp((pos.x() - trackLeft()) / trackSpan(), 0.0, 1.0);
    return minimum() + static_cast<int>(std::lround(t * static_cast<double>(maximum() - minimum())));
}

void TrackSlider::updateEmphasis() {
    const double target = isEnabled() && (hovered_ || dragging_ || hasFocus()) ? 1.0 : 0.0;
    const double current = emphasis_->currentValue().isValid() ? emphasis_->currentValue().toDouble() : 0.0;
    if (emphasis_->state() == QAbstractAnimation::Running && qFuzzyCompare(emphasis_->endValue().toDouble(), target)) {
        return;
    }
    emphasis_->stop();
    emphasis_->setStartValue(current);
    emphasis_->setEndValue(target);
    // Shorter when already part-way, so reversing mid-animation keeps the same speed.
    const int full = motionMs(ybz::motion::hover);
    emphasis_->setDuration(static_cast<int>(std::lround(full * std::abs(target - current))));
    if (emphasis_->duration() <= 0) {
        emphasis_->setStartValue(target);
        emphasis_->setDuration(1);
    }
    emphasis_->start();
}

void TrackSlider::paintEvent(QPaintEvent* event) {
    if (nativeContrastActive()) {  // Windows high contrast: the native slider in system colours
        QSlider::paintEvent(event);
        return;
    }
    const ybz::Palette& t = currentPalette();
    const double e = emphasis_->currentValue().isValid() ? emphasis_->currentValue().toDouble() : 0.0;
    const bool enabled = isEnabled() && maximum() > minimum();

    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);

    const double thickness = ybz::track::rest + (ybz::track::hover - ybz::track::rest) * e;
    // Odd thicknesses land on whole device pixels at rest (3 px track, 1x screens).
    const double cy = std::floor(height() / 2.0) + 0.5;
    const double left = trackLeft();
    const double right = left + trackSpan();
    const auto bar = [&](double x0, double x1, const QColor& color) {
        if (x1 - x0 <= 0.0) return;
        QPainterPath path;
        path.addRoundedRect(QRectF(x0, cy - thickness / 2.0, x1 - x0, thickness), thickness / 2.0, thickness / 2.0);
        p.fillPath(path, color);
    };

    // Empty track: the input-edge grey, one step lighter in dark so it reads on the chrome surface
    // (trackInk(); never the played ink, also in the high-contrast palettes).
    bar(left, right, ink(trackInk(t)));
    if (!enabled) return;

    const double played = xFor(value());
    // Hover preview: the span between the playhead and the mouse in the ghost grey.
    if (hoverX_ > played && !dragging_ && e > 0.0 && t.text5 != t.text1) {
        QColor ghost = ink(t.text5);
        ghost.setAlphaF(static_cast<float>(e));
        bar(played, std::min(hoverX_, right), ghost);
    }
    bar(left, played, ink(t.text1));

    if (e > 0.0) {
        // Playhead: grows with the track; a ring in the chrome ground separates it from the fill.
        const double d = ybz::track::playhead * e;
        p.setBrush(ink(t.surface1));
        p.drawEllipse(QPointF(played, cy), d / 2.0 + 1.5, d / 2.0 + 1.5);
        p.setBrush(ink(t.text1));
        p.drawEllipse(QPointF(played, cy), d / 2.0, d / 2.0);
    }
    if (hasFocus()) {
        // Keyboard focus: the 2 px focus ring around the playhead, 2 px off it.
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(ink(t.text1), ybz::size::borderFocus));
        const double r = ybz::track::playhead / 2.0 + ybz::size::borderFocus + ybz::size::borderFocus / 2.0;
        p.drawEllipse(QPointF(played, cy), r, r);
    }
}

void TrackSlider::enterEvent(QEnterEvent* event) {
    hovered_ = true;
    hoverX_ = event->position().x();
    updateEmphasis();
    QSlider::enterEvent(event);
}

void TrackSlider::leaveEvent(QEvent* event) {
    hovered_ = false;
    hoverX_ = -1.0;
    updateEmphasis();
    update();
    QSlider::leaveEvent(event);
}

void TrackSlider::focusInEvent(QFocusEvent* event) {
    updateEmphasis();
    QSlider::focusInEvent(event);
}

void TrackSlider::focusOutEvent(QFocusEvent* event) {
    updateEmphasis();
    QSlider::focusOutEvent(event);
}

void TrackSlider::changeEvent(QEvent* event) {
    if (event->type() == QEvent::EnabledChange) updateEmphasis();
    QSlider::changeEvent(event);
}

void TrackSlider::mousePressEvent(QMouseEvent* event) {
    if (event->button() != Qt::LeftButton || maximum() <= minimum()) {
        QSlider::mousePressEvent(event);
        return;
    }
    dragging_ = true;
    setSliderDown(true);
    setValue(valueAt(event->position()));
    updateEmphasis();
    event->accept();
}

void TrackSlider::mouseMoveEvent(QMouseEvent* event) {
    if (!dragging_) {
        hoverX_ = event->position().x();
        update();
        QSlider::mouseMoveEvent(event);
        return;
    }
    setValue(valueAt(event->position()));
    event->accept();
}

void TrackSlider::mouseReleaseEvent(QMouseEvent* event) {
    if (!dragging_) {
        QSlider::mouseReleaseEvent(event);
        return;
    }
    dragging_ = false;
    setSliderDown(false);
    hoverX_ = event->position().x();
    updateEmphasis();
    event->accept();
}

// ------------------------------------------------------------------ SeekSlider

SeekSlider::SeekSlider(QWidget* parent) : TrackSlider(parent) {
    setRange(0, 0);
}

void SeekSlider::mousePressEvent(QMouseEvent* event) {
    const bool seeking = event->button() == Qt::LeftButton && maximum() > minimum();
    TrackSlider::mousePressEvent(event);
    if (seeking) Q_EMIT seekRequested(value(), false);
}

void SeekSlider::mouseMoveEvent(QMouseEvent* event) {
    if (!dragging_) {
        if (maximum() > minimum()) Q_EMIT hovered(valueAt(event->position()), event->globalPosition().toPoint());
        TrackSlider::mouseMoveEvent(event);
        return;
    }
    const int before = value();
    TrackSlider::mouseMoveEvent(event);
    if (value() != before) Q_EMIT seekRequested(value(), false);
}

void SeekSlider::mouseReleaseEvent(QMouseEvent* event) {
    const bool wasDragging = dragging_;
    TrackSlider::mouseReleaseEvent(event);
    if (wasDragging) Q_EMIT seekRequested(value(), true);
}

void SeekSlider::leaveEvent(QEvent* event) {
    Q_EMIT hoverEnded();
    TrackSlider::leaveEvent(event);
}

void SeekSlider::keyPressEvent(QKeyEvent* event) {
    if (maximum() <= minimum()) {
        TrackSlider::keyPressEvent(event);
        return;
    }
    int target = value();
    switch (event->key()) {
        case Qt::Key_Left: target -= pageStep(); break;
        case Qt::Key_Right: target += pageStep(); break;
        case Qt::Key_Home: target = minimum(); break;
        case Qt::Key_End: target = maximum(); break;
        default: TrackSlider::keyPressEvent(event); return;
    }
    setValue(target);  // clamped by QSlider
    Q_EMIT seekRequested(value(), true);
    event->accept();
}

}  // namespace yp::ui
