#pragma once

#include "core/PlaybackEngine.h"
#include "core/PlaybackStateMachine.h"

#include <QHash>

#include <atomic>
#include <optional>
#ifndef Q_OS_WIN
#include <functional>
#include <memory>
#endif

struct mpv_handle;
struct mpv_event_property;
#ifndef Q_OS_WIN
class QOpenGLContext;
#endif

namespace yp::mpv {

#ifndef Q_OS_WIN
class MpvRenderContext;
#endif

// libmpv-backed IPlaybackEngine. On Windows mpv presents into the attached native window with
// vo=gpu-next / gpu-api=d3d11 / hwdec=auto-safe (ADR-003); on macOS/Linux it renders through
// mpv's OpenGL render API (vo=libmpv) into the widget from createVideoWidget() (ADR-022).
// mpv runs its own threads; its wakeup callback only queues a drain of the event queue onto
// this object's thread.
class MpvEngine final : public IPlaybackEngine {
    Q_OBJECT
public:
    explicit MpvEngine(QObject* parent = nullptr);
    // Terminates mpv. Windows: the attached window must still exist. macOS/Linux: frees the
    // renderer first, making its GL context current (the video widget may still be alive).
    ~MpvEngine() override;
    MpvEngine(const MpvEngine&) = delete;
    MpvEngine& operator=(const MpvEngine&) = delete;

#ifndef Q_OS_WIN
    // Call before QApplication exists. macOS: makes every OpenGL context a 4.1 core profile one
    // (the video widget's context is shared with the window's, and on macOS shared contexts must
    // have the same profile, so it must be the process default). Apple's default is a 2.1 legacy
    // context (GLSL 1.20), the least capable target for mpv's renderer; with 4.1 core, hwdec
    // auto-safe uses VideoToolbox zero-copy (measured in tst_mpvengine). Linux: no change (the
    // driver's default compatibility context is used).
    static void setDefaultSurfaceFormat();

    // An MpvGlWidget (QOpenGLWidget) child of `parent`; initializes mpv. nullptr if mpv failed.
    QWidget* createVideoWidget(QWidget* parent) override;

    // The render-API path without a widget (createVideoWidget() uses it; tests call it directly
    // with an offscreen GL context). Initializes mpv with vo=libmpv. Until a renderer exists,
    // open() is held back (mpv cannot start video without one) and replayed by createRenderContext().
    bool initializeRenderOutput();
    // Creates mpv's renderer on `gl`, which must be current, on the GUI thread. The engine owns
    // it (one per engine) and frees it in its destructor, before mpv, through `makeCurrent` and
    // `doneCurrent`. nullptr on failure (errorOccurred() is emitted; playback goes on without video).
    MpvRenderContext* createRenderContext(QOpenGLContext* gl, std::function<void()> makeCurrent,
                                          std::function<void()> doneCurrent);
    // Frees the renderer now (its GL context is going away). Video stops until a new renderer
    // exists; the file keeps playing.
    void destroyRenderContext();
#endif
    // Windows only (ADR-003). On macOS/Linux it returns false: use createVideoWidget().
    bool attachVideoOutput(quintptr nativeWindow) override;
    void open(const QString& path, double startSeconds = 0.0) override;
    void play() override;
    void pause() override;
    void stop() override;
    void seek(double seconds, SeekMode mode) override;
    void frameStep(bool backward) override;
    void setSpeed(double speed) override;
    void setAbLoop(double a, double b) override;
    void setVolume(int percent) override;
    void setMuted(bool muted) override;
    void setAudioDelay(double seconds) override;
    void setAudioDevice(const QString& name) override;
    void setAudioChannels(const QString& layout) override;
    void selectTrack(TrackType type, int id) override;
    void addSubtitleFile(const QString& path) override;
    void setSubtitleDelay(double seconds) override;
    void setSubtitleStyle(const SubtitleStyle& style) override;
    void setAspectOverride(double ratio) override;
    void setRotation(int degrees) override;
    void setFlip(bool horizontal, bool vertical) override;
    void seekChapter(int index) override;
    void screenshot(const QString& path, bool withSubtitles) override;
    void showMessage(const QString& text, int milliseconds = 1500) override;
    void applySettings(const EngineSettings& settings) override;

    [[nodiscard]] PlaybackState state() const override { return state_; }
    [[nodiscard]] double position() const override { return position_; }
    [[nodiscard]] double duration() const override { return duration_; }
    [[nodiscard]] double speed() const override { return speed_; }
    [[nodiscard]] int volume() const override { return volume_; }
    [[nodiscard]] bool isMuted() const override { return muted_; }
    [[nodiscard]] double audioDelay() const override { return audioDelay_; }
    [[nodiscard]] double subtitleDelay() const override { return subtitleDelay_; }
    [[nodiscard]] QString audioDevice() const override { return audioDevice_; }
    [[nodiscard]] QList<AudioDevice> audioDevices() const override { return audioDevices_; }
    [[nodiscard]] QList<Track> tracks() const override { return tracks_; }
    [[nodiscard]] QList<Chapter> chapters() const override { return chapters_; }
    [[nodiscard]] int currentChapter() const override { return currentChapter_; }
    [[nodiscard]] MediaInfo mediaInfo() const override { return info_; }
    [[nodiscard]] PlaybackStats stats() const override;
    [[nodiscard]] QList<std::pair<QString, QString>> diagnostics() const override;

private:
    enum class Request { SubtitleFile, Screenshot };
    struct Pending {
        Request kind = Request::SubtitleFile;
        QString path;
    };

    void drainEvents();
    void handlePropertyChange(const mpv_event_property& prop, quint64 id);
    void handleReply(quint64 id, int error);
    void handleDeviceList(const QList<AudioDevice>& devices);
    void apply(PlaybackEvent event);
    void fail(const QString& reason);
    void setPause(bool paused);
    void rebuildVideoFilters();
    [[nodiscard]] QString sharpenShaderPath();
    void setString(const char* name, const QByteArray& value);
    void setDouble(const char* name, double value);
    void command(std::initializer_list<QByteArray> args, quint64 replyId = 0);
    quint64 track(Request kind, const QString& path);
    [[nodiscard]] bool ready() const;

    mpv_handle* mpv_ = nullptr;
    bool initialized_ = false;
    std::atomic<bool> drainQueued_{false};
    quint64 nextReplyId_ = 1;
    QHash<quint64, Pending> pending_;

    PlaybackState state_ = PlaybackState::Idle;
    bool paused_ = false;
    double position_ = 0.0;
    double lastEmittedPosition_ = -1.0;
    double duration_ = 0.0;
    double speed_ = 1.0;
    int volume_ = 100;
    bool muted_ = false;
    double audioDelay_ = 0.0;
    double subtitleDelay_ = 0.0;
    QString audioDevice_ = QStringLiteral("auto");
    QList<AudioDevice> audioDevices_;
    QList<Track> tracks_;
    QList<Chapter> chapters_;
    int currentChapter_ = -1;
    bool flipH_ = false;
    bool flipV_ = false;
    int denoise_ = 0;
    QString vfChain_;
    QString afChain_;
    QString shaderPath_;
    std::optional<EngineSettings> applied_;
    MediaInfo info_;
    bool infoDirty_ = false;
    QString lastPath_;
#ifndef Q_OS_WIN
    struct HeldOpen {
        QString path;
        double startSeconds = 0.0;
    };
    std::unique_ptr<MpvRenderContext> render_;
    bool awaitRenderer_ = false;  // render-API output, no renderer attempt yet: hold open()
    std::optional<HeldOpen> heldOpen_;
    int videoToRestore_ = 0;  // video track deselected by destroyRenderContext()
#endif
};

}  // namespace yp::mpv
