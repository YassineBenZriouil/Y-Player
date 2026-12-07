#pragma once

#include <QWidget>

namespace yp::ui {

// The video area and its mouse input.
// Windows: a native child window the engine presents into (ADR-003). Qt never paints it; the
// backend owns every pixel, including the black idle background.
// macOS/Linux: a plain black widget that hosts the engine's own video widget (ADR-022, see
// setSurface()); input still arrives here.
class VideoWidget : public QWidget {
    Q_OBJECT
public:
    explicit VideoWidget(QWidget* parent = nullptr);

#ifdef Q_OS_WIN
    [[nodiscard]] QPaintEngine* paintEngine() const override { return nullptr; }
#else
    // Call once. Fills this widget with `surface` (IPlaybackEngine::createVideoWidget()), which draws the
    // picture. Mouse events pass through it to this widget.
    void setSurface(QWidget* surface);
#endif

    // Borderless windows have no title bar; let a left-drag on the video move the window.
    void setDragMovesWindow(bool on) { dragMovesWindow_ = on; }

Q_SIGNALS:
    void doubleClicked();
    void contextMenuRequested(const QPoint& globalPos);
    void mouseMoved();  // any movement, buttons or not (fullscreen auto-hide)

protected:
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;

private:
    bool dragMovesWindow_ = false;
    QPoint pressPos_{-1, -1};
};

}  // namespace yp::ui
