#pragma once

#include <QObject>
#include <QSize>

#include <atomic>
#include <functional>
#include <memory>

struct mpv_handle;
struct mpv_render_context;
class QOpenGLContext;

namespace yp::mpv {

// mpv's OpenGL renderer (render API, vo=libmpv) bound to one QOpenGLContext (ADR-022). macOS/Linux
// only. MpvGlWidget draws through it in the app; tst_mpvengine drives the same code with an
// offscreen context and framebuffer object.
//
// Threading: GUI thread only, and every call needs the GL context it was created with to be current
// (mpv's render API rule). mpv's update callback arrives on an mpv thread; it only queues
// frameReady() onto this object's thread, coalescing bursts.
//
// Lifetime: owned by MpvEngine (only one renderer per mpv core). The destructor makes the GL
// context current through `makeCurrent`, frees mpv's renderer and calls `doneCurrent`; MpvEngine
// runs it before mpv_terminate_destroy. Freeing it while a file plays disables video for that file.
class MpvRenderContext final : public QObject {
    Q_OBJECT
public:
    // Creates mpv's renderer on `gl`, which must be current. nullptr on failure (logged).
    // `makeCurrent`/`doneCurrent` make `gl` current again later (for the destructor).
    static std::unique_ptr<MpvRenderContext> create(mpv_handle* mpv, QOpenGLContext* gl,
                                                    std::function<void()> makeCurrent,
                                                    std::function<void()> doneCurrent);
    ~MpvRenderContext() override;
    MpvRenderContext(const MpvRenderContext&) = delete;
    MpvRenderContext& operator=(const MpvRenderContext&) = delete;

    [[nodiscard]] QOpenGLContext* glContext() const { return gl_; }

    // Draws the current video frame (or black) into the framebuffer object `fbo` (0 = the
    // surface's default framebuffer), `pixels` in device pixels. `flipY` for a bottom-up target
    // such as a window's or a QOpenGLWidget's framebuffer. May block until the frame's display time.
    void render(quint32 fbo, QSize pixels, bool flipY);
    // The frame drawn by render() reached the screen (QOpenGLWidget::frameSwapped). Optional,
    // improves timing; call it either after every presented frame or never.
    void reportSwap();

Q_SIGNALS:
    void frameReady();  // a new frame, or a redraw, is due: call render()

private:
    MpvRenderContext(mpv_render_context* ctx, QOpenGLContext* gl, std::function<void()> makeCurrent,
                     std::function<void()> doneCurrent);

    mpv_render_context* ctx_ = nullptr;
    QOpenGLContext* gl_ = nullptr;
    std::function<void()> makeCurrent_;
    std::function<void()> doneCurrent_;
    std::atomic<bool> updateQueued_{false};
};

}  // namespace yp::mpv
