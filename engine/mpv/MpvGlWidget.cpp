#include "engine/mpv/MpvGlWidget.h"

#include "engine/mpv/MpvEngine.h"
#include "engine/mpv/MpvRenderContext.h"

#include <QOpenGLContext>
#include <QOpenGLFunctions>

namespace yp::mpv {

MpvGlWidget::MpvGlWidget(MpvEngine& engine, QWidget* parent) : QOpenGLWidget(parent), engine_(&engine) {
    // mpv repaints the whole picture every frame; nothing is preserved between frames.
    setUpdateBehavior(QOpenGLWidget::NoPartialUpdate);
}

MpvGlWidget::~MpvGlWidget() {
    // ~QOpenGLWidget destroys the context after this body; this part of the object is gone then.
    disconnect(contextGone_);
    releaseRenderer();
}

void MpvGlWidget::initializeGL() {
    // The context is destroyed when the widget is, or replaced when it moves to another top-level
    // window; mpv's renderer must be freed first, with that context current.
    disconnect(contextGone_);
    contextGone_ = connect(context(), &QOpenGLContext::aboutToBeDestroyed, this, &MpvGlWidget::releaseRenderer,
            Qt::DirectConnection);
    if (engine_.isNull()) return;
    render_ = engine_->createRenderContext(
        context(), [this] { makeCurrent(); }, [this] { doneCurrent(); });
    if (render_.isNull()) return;  // the engine reported it; the widget stays black
    connect(render_.data(), &MpvRenderContext::frameReady, this, qOverload<>(&QWidget::update));
    connect(this, &QOpenGLWidget::frameSwapped, render_.data(), &MpvRenderContext::reportSwap);
}

void MpvGlWidget::paintGL() {
    if (!render_.isNull()) {
        // QOpenGLWidget renders into an FBO sized in device pixels; mpv draws bottom-up into it.
        render_->render(defaultFramebufferObject(), size() * devicePixelRatioF(), true);
        return;
    }
    QOpenGLFunctions* gl = context()->functions();
    gl->glClearColor(0.0F, 0.0F, 0.0F, 1.0F);
    gl->glClear(GL_COLOR_BUFFER_BIT);
}

void MpvGlWidget::releaseRenderer() {
    if (render_.isNull() || engine_.isNull()) return;
    engine_->destroyRenderContext();  // makes this widget's context current through the renderer
}

}  // namespace yp::mpv
