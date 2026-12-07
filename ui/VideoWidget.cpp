#include "ui/VideoWidget.h"

#include <QApplication>
#include <QContextMenuEvent>
#include <QMouseEvent>
#include <QWindow>
#ifndef Q_OS_WIN
#include <QVBoxLayout>
#endif

namespace yp::ui {

VideoWidget::VideoWidget(QWidget* parent) : QWidget(parent) {
#ifdef Q_OS_WIN
    setAttribute(Qt::WA_NativeWindow);
    setAttribute(Qt::WA_PaintOnScreen);
    setAttribute(Qt::WA_NoSystemBackground);
#else
    // Black until (and around) the engine's video widget; no native window of its own.
    setAutoFillBackground(true);
    QPalette black = palette();
    black.setColor(QPalette::Window, Qt::black);
    setPalette(black);
#endif
    setMinimumSize(160, 90);
    setMouseTracking(true);
}

#ifndef Q_OS_WIN
void VideoWidget::setSurface(QWidget* surface) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    // The double-click, context-menu, drag and auto-hide handling below stays in this widget.
    surface->setAttribute(Qt::WA_TransparentForMouseEvents);
    surface->setFocusPolicy(Qt::NoFocus);
    layout->addWidget(surface);
}
#endif

void VideoWidget::mouseDoubleClickEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) Q_EMIT doubleClicked();
    QWidget::mouseDoubleClickEvent(event);
}

void VideoWidget::mousePressEvent(QMouseEvent* event) {
    pressPos_ = event->button() == Qt::LeftButton ? event->position().toPoint() : QPoint(-1, -1);
    QWidget::mousePressEvent(event);
}

void VideoWidget::mouseMoveEvent(QMouseEvent* event) {
    Q_EMIT mouseMoved();
    // Start the move only once the mouse really drags, so double-click still works.
    const bool dragged = pressPos_.x() >= 0 && (event->buttons() & Qt::LeftButton) &&
                         (event->position().toPoint() - pressPos_).manhattanLength() >= QApplication::startDragDistance();
    if (dragMovesWindow_ && dragged && window()->windowHandle() != nullptr) {
        pressPos_ = QPoint(-1, -1);
        window()->windowHandle()->startSystemMove();
        return;
    }
    QWidget::mouseMoveEvent(event);
}

void VideoWidget::contextMenuEvent(QContextMenuEvent* event) { Q_EMIT contextMenuRequested(event->globalPos()); }

}  // namespace yp::ui
