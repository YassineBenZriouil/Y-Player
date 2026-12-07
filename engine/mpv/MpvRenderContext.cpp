#include "engine/mpv/MpvRenderContext.h"

#include <QGuiApplication>
#include <QLoggingCategory>
#include <QOpenGLContext>

#include <mpv/client.h>
#include <mpv/render_gl.h>

#include <utility>
#include <vector>

Q_DECLARE_LOGGING_CATEGORY(lcMpv)

namespace yp::mpv {
namespace {

void* procAddress(void* ctx, const char* name) {
    // A function pointer handed to mpv as void*, as its OpenGL init params require.
    return reinterpret_cast<void*>(static_cast<QOpenGLContext*>(ctx)->getProcAddress(name));
}

}  // namespace

std::unique_ptr<MpvRenderContext> MpvRenderContext::create(mpv_handle* mpv, QOpenGLContext* gl,
                                                           std::function<void()> makeCurrent,
                                                           std::function<void()> doneCurrent) {
    if (mpv == nullptr || gl == nullptr || QOpenGLContext::currentContext() != gl) {
        qCCritical(lcMpv) << "render context: no current OpenGL context";
        return nullptr;
    }
#ifdef Q_OS_MACOS
    if (gl->format().majorVersion() < 3) {  // measured: mpv then decodes with videotoolbox-copy
        qCWarning(lcMpv) << "render context: OpenGL" << gl->format().majorVersion() << "legacy context; call"
                         << "MpvEngine::setDefaultSurfaceFormat() before QApplication for VideoToolbox interop";
    }
#endif
    // Field by field: older libmpv (Ubuntu 24.04's 0.37) has a third, deprecated member, and a
    // partial brace list would trip GCC's -Wmissing-field-initializers.
    mpv_opengl_init_params glInit{};
    glInit.get_proc_address = &procAddress;
    glInit.get_proc_address_ctx = gl;
    char apiType[] = MPV_RENDER_API_TYPE_OPENGL;
    std::vector<mpv_render_param> params{
        {MPV_RENDER_PARAM_API_TYPE, apiType},
        {MPV_RENDER_PARAM_OPENGL_INIT_PARAMS, &glInit},
    };
    // Linux: hand mpv the display connection Qt uses, for hardware-decoding interop (VA-API).
    // Both are null on macOS and when Qt runs on another platform plugin.
#if QT_CONFIG(xcb)
    if (auto* x11 = qGuiApp->nativeInterface<QNativeInterface::QX11Application>(); x11 != nullptr && x11->display()) {
        params.push_back({MPV_RENDER_PARAM_X11_DISPLAY, x11->display()});
    }
#endif
#if QT_CONFIG(wayland)
    if (auto* wl = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>(); wl != nullptr && wl->display()) {
        params.push_back({MPV_RENDER_PARAM_WL_DISPLAY, wl->display()});
    }
#endif
    params.push_back({MPV_RENDER_PARAM_INVALID, nullptr});

    mpv_render_context* ctx = nullptr;
    if (const int err = mpv_render_context_create(&ctx, mpv, params.data()); err < 0) {
        qCCritical(lcMpv) << "mpv_render_context_create failed:" << mpv_error_string(err);
        return nullptr;
    }
    std::unique_ptr<MpvRenderContext> self(new MpvRenderContext(ctx, gl, std::move(makeCurrent), std::move(doneCurrent)));
    mpv_render_context_set_update_callback(
        ctx,
        [](void* p) {
            // Runs on an mpv thread: no mpv or GL calls here, only queue one frameReady().
            auto* that = static_cast<MpvRenderContext*>(p);
            if (!that->updateQueued_.exchange(true)) {
                QMetaObject::invokeMethod(
                    that,
                    [that] {
                        that->updateQueued_ = false;
                        Q_EMIT that->frameReady();
                    },
                    Qt::QueuedConnection);
            }
        },
        self.get());
    return self;
}

MpvRenderContext::MpvRenderContext(mpv_render_context* ctx, QOpenGLContext* gl, std::function<void()> makeCurrent,
                                   std::function<void()> doneCurrent)
    : ctx_(ctx), gl_(gl), makeCurrent_(std::move(makeCurrent)), doneCurrent_(std::move(doneCurrent)) {}

MpvRenderContext::~MpvRenderContext() {
    if (makeCurrent_) makeCurrent_();
    mpv_render_context_set_update_callback(ctx_, nullptr, nullptr);  // no callback runs after this returns
    mpv_render_context_free(ctx_);  // waits for mpv to drop the video output; needs the GL context
    if (doneCurrent_) doneCurrent_();
    // Already queued frameReady() calls are discarded with this QObject.
}

void MpvRenderContext::render(quint32 fbo, QSize pixels, bool flipY) {
    mpv_opengl_fbo target{static_cast<int>(fbo), pixels.width(), pixels.height(), 0};
    int flip = flipY ? 1 : 0;
    mpv_render_param params[] = {
        {MPV_RENDER_PARAM_OPENGL_FBO, &target},
        {MPV_RENDER_PARAM_FLIP_Y, &flip},
        {MPV_RENDER_PARAM_INVALID, nullptr},
    };
    if (const int err = mpv_render_context_render(ctx_, params); err < 0) {
        qCWarning(lcMpv) << "mpv_render_context_render failed:" << mpv_error_string(err);
    }
}

void MpvRenderContext::reportSwap() { mpv_render_context_report_swap(ctx_); }

}  // namespace yp::mpv
