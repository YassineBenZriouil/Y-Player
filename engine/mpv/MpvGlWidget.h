#pragma once

#include <QOpenGLWidget>
#include <QPointer>

namespace yp::mpv {

class MpvEngine;
class MpvRenderContext;

// The video picture on macOS/Linux (ADR-022): a QOpenGLWidget that asks its engine for mpv's
// OpenGL renderer once its GL context exists (initializeGL) and draws every frame mpv announces.
// Created by MpvEngine::createVideoWidget(); the UI only sees a QWidget and handles input itself.
//
// Lifetime: the engine owns the renderer. Whichever goes first frees it: ~MpvEngine (making this
// widget's context current) or this widget's GL context (aboutToBeDestroyed: widget destroyed or
// moved to another window). Both sides hold QPointers, so neither order dangles.
class MpvGlWidget final : public QOpenGLWidget {
    Q_OBJECT
public:
    MpvGlWidget(MpvEngine& engine, QWidget* parent);
    ~MpvGlWidget() override;
    MpvGlWidget(const MpvGlWidget&) = delete;
    MpvGlWidget& operator=(const MpvGlWidget&) = delete;

protected:
    void initializeGL() override;
    void paintGL() override;

private:
    void releaseRenderer();

    QPointer<MpvEngine> engine_;
    QPointer<MpvRenderContext> render_;
    QMetaObject::Connection contextGone_;
};

}  // namespace yp::mpv
