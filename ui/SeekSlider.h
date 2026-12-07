#pragma once

#include <QSlider>

class QVariantAnimation;

namespace yp::ui {

// Horizontal YBZ track (ADR-024): a thin rounded track whose played part is drawn in the primary
// ink. While hovered, dragged or focused it grows one step and shows a round playhead; the growth
// runs for motion.hover (150 ms) and is instant under reduced motion. Clicking jumps to the point
// under the mouse. Colours are read from the current palette on every paint; under Windows high
// contrast the native slider is drawn instead. Used for the volume and, through SeekSlider, the
// timeline.
class TrackSlider : public QSlider {
    Q_OBJECT
public:
    explicit TrackSlider(QWidget* parent = nullptr);

    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;
    void enterEvent(QEnterEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void focusInEvent(QFocusEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void changeEvent(QEvent* event) override;

    // Value under a point, on the same geometry the track is painted with.
    [[nodiscard]] int valueAt(const QPointF& pos) const;
    // Starts the grow / shrink animation towards the current hover, drag and focus state.
    void updateEmphasis();

    bool dragging_ = false;

private:
    [[nodiscard]] double trackLeft() const;
    [[nodiscard]] double trackSpan() const;
    [[nodiscard]] double xFor(int v) const;

    QVariantAnimation* emphasis_ = nullptr;  // 0 = rest, 1 = hover
    bool hovered_ = false;
    double hoverX_ = -1.0;  // mouse x while hovered (ghost preview of the hovered span), -1 = none
};

// Timeline: millisecond track that jumps to the clicked point. While dragging it asks for fast
// keyframe seeks; on release it asks for one exact seek.
class SeekSlider : public TrackSlider {
    Q_OBJECT
public:
    explicit SeekSlider(QWidget* parent = nullptr);

    [[nodiscard]] bool isDragging() const { return dragging_; }

Q_SIGNALS:
    void seekRequested(int milliseconds, bool exact);
    void hovered(int milliseconds, const QPoint& globalPos);  // time under the mouse (not dragging)
    void hoverEnded();

protected:
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
};

}  // namespace yp::ui
