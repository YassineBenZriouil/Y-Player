// Integration tests: the real libmpv engine, muted.
// Windows: presenting into a small native window (ADR-003).
// macOS/Linux: drawing through the render API (ADR-022) into an offscreen OpenGL framebuffer
// object -- the same MpvRenderContext code the video widget uses, but no window ever exists.
// Media: tests/media (regenerate with tests/media/generate.sh).

#include "engine/mpv/MpvEngine.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QWidget>
#ifndef Q_OS_WIN
#include "engine/mpv/MpvRenderContext.h"

#include <QImage>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>
#include <QOpenGLWidget>
#include <QPointer>
#endif

#ifdef Q_OS_WIN
#include <windows.h>
#include <objbase.h>
#include <tlhelp32.h>
#else
#include <clocale>
#endif
#ifdef Q_OS_MACOS
#include <mach/mach.h>
#endif

#include <memory>

using yp::PlaybackState;
using yp::SeekMode;
using yp::mpv::MpvEngine;

namespace {

constexpr int kLoadTimeoutMs = 15000;

QString media(const char* name) { return QDir(QStringLiteral(YP_TEST_MEDIA_DIR)).filePath(QString::fromLatin1(name)); }

#ifdef Q_OS_WIN
DWORD handleCount() {
    DWORD n = 0;
    GetProcessHandleCount(GetCurrentProcess(), &n);
    return n;
}

int threadCount() {
    const HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    THREADENTRY32 te{};
    te.dwSize = sizeof te;
    int n = 0;
    for (BOOL ok = Thread32First(snap, &te); ok; ok = Thread32Next(snap, &te)) {
        if (te.th32OwnerProcessID == GetCurrentProcessId()) ++n;
    }
    CloseHandle(snap);
    return n;
}
#else
// Open file descriptors (/dev/fd is per process on macOS and a link to /proc/self/fd on Linux).
qsizetype handleCount() { return QDir(QStringLiteral("/dev/fd")).entryList(QDir::AllEntries | QDir::System | QDir::NoDotAndDotDot).size(); }

int threadCount() {
#ifdef Q_OS_MACOS
    thread_act_array_t threads = nullptr;
    mach_msg_type_number_t n = 0;
    if (task_threads(mach_task_self(), &threads, &n) != KERN_SUCCESS) return 0;
    for (mach_msg_type_number_t i = 0; i < n; ++i) mach_port_deallocate(mach_task_self(), threads[i]);
    vm_deallocate(mach_task_self(), reinterpret_cast<vm_address_t>(threads), n * sizeof(thread_act_t));
    return static_cast<int>(n);
#else
    return static_cast<int>(QDir(QStringLiteral("/proc/self/task")).entryList(QDir::Dirs | QDir::NoDotAndDotDot).size());
#endif
}
#endif

}  // namespace

class TestMpvEngine : public QObject {
    Q_OBJECT

#ifdef Q_OS_WIN
    // Declared before the engine so it is destroyed after it (the engine presents into it).
    std::unique_ptr<QWidget> window_;
#else
    // Offscreen render target, declared before the engine so it outlives it: ~MpvEngine frees
    // the renderer with this context current. Never a window: QOffscreenSurface + an FBO.
    std::unique_ptr<QOpenGLContext> gl_;
    std::unique_ptr<QOffscreenSurface> surface_;
    std::unique_ptr<QOpenGLFramebufferObject> fbo_;
    QPointer<yp::mpv::MpvRenderContext> render_;
    int framesRendered_ = 0;
#endif
    std::unique_ptr<MpvEngine> engine_;

#ifdef Q_OS_WIN
    bool createEngine() {
        if (!window_) {
            window_ = std::make_unique<QWidget>();
            window_->setAttribute(Qt::WA_NativeWindow);
            window_->resize(320, 240);
            window_->show();
        }
        engine_ = std::make_unique<MpvEngine>();
        if (!engine_->attachVideoOutput(static_cast<quintptr>(window_->winId()))) return false;
        engine_->setMuted(true);
        return true;
    }
#else
    bool createEngine() {
        engine_ = std::make_unique<MpvEngine>();
        if (!engine_->initializeRenderOutput()) return false;
        engine_->setMuted(true);
        return attachRenderer();
    }

    // What MpvGlWidget::initializeGL does, against the offscreen context.
    bool attachRenderer() {
        if (!gl_->makeCurrent(surface_.get())) return false;
        render_ = engine_->createRenderContext(
            gl_.get(), [this] { gl_->makeCurrent(surface_.get()); }, [this] { gl_->doneCurrent(); });
        if (render_.isNull()) return false;
        // Like the widget's update(): draw every frame mpv announces, so mpv never waits on us.
        connect(render_.data(), &yp::mpv::MpvRenderContext::frameReady, this, [this] {
            gl_->makeCurrent(surface_.get());
            render_->render(fbo_->handle(), fbo_->size(), false);
            ++framesRendered_;
        });
        return true;
    }

    // Share of pixels in the last drawn frame that are clearly not black (0..1).
    [[nodiscard]] double litFraction() const {
        gl_->makeCurrent(surface_.get());
        const QImage image = fbo_->toImage();
        qsizetype lit = 0;
        for (int y = 0; y < image.height(); ++y) {
            for (int x = 0; x < image.width(); ++x) lit += qGray(image.pixel(x, y)) > 24 ? 1 : 0;
        }
        return static_cast<double>(lit) / static_cast<double>(image.width() * image.height());
    }

    // Frames keep arriving and the target holds a real picture.
    void verifyPicture(const char* where) {
        const int before = framesRendered_;
        QVERIFY2(QTest::qWaitFor([&] { return framesRendered_ >= before + 5; }, 5000),
                 qPrintable(QStringLiteral("%1: only %2 new frames").arg(QLatin1String(where)).arg(framesRendered_ - before)));
        const double lit = litFraction();
        QVERIFY2(lit > 0.5, qPrintable(QStringLiteral("%1: %2 of the frame is lit").arg(QLatin1String(where)).arg(lit)));
    }
#endif

    [[nodiscard]] int countTracks(yp::TrackType type) const {
        int n = 0;
        for (const yp::Track& t : engine_->tracks()) n += t.type == type ? 1 : 0;
        return n;
    }

    template <typename Pred>
    [[nodiscard]] int findTrack(yp::TrackType type, Pred pred) const {
        for (const yp::Track& t : engine_->tracks()) {
            if (t.type == type && pred(t)) return t.id;
        }
        return 0;
    }

    [[nodiscard]] int selectedTrack(yp::TrackType type) const {
        return findTrack(type, [](const yp::Track& t) { return t.selected; });
    }

    bool openAndWaitPlaying(const QString& path) {
        engine_->open(path);
        return QTest::qWaitFor([&] { return engine_->state() == PlaybackState::Playing; }, kLoadTimeoutMs);
    }

private Q_SLOTS:
    void initTestCase() {
#ifndef Q_OS_WIN
        std::setlocale(LC_NUMERIC, "C");  // mpv_create() requires it; QApplication set the user's locale
        gl_ = std::make_unique<QOpenGLContext>();
        if (!gl_->create()) {
            QSKIP(qPrintable(QStringLiteral("no OpenGL context on the \"%1\" platform plugin (not an engine failure)")
                                 .arg(QGuiApplication::platformName())));
        }
        surface_ = std::make_unique<QOffscreenSurface>();
        surface_->setFormat(gl_->format());
        surface_->create();
        QVERIFY(gl_->makeCurrent(surface_.get()));
        fbo_ = std::make_unique<QOpenGLFramebufferObject>(QSize(320, 240));
        qInfo("OpenGL %d.%d on %s", gl_->format().majorVersion(), gl_->format().minorVersion(),
              qPrintable(QGuiApplication::platformName()));
#endif
    }

    void init() {
#ifdef Q_OS_WIN
        if (!createEngine()) QSKIP("no D3D11 video output in this environment (not an engine failure)");
#else
        QVERIFY(createEngine());
#endif
    }

    void cleanup() { engine_.reset(); }

    void cleanupTestCase() {
#ifdef Q_OS_WIN
        window_.reset();
#else
        if (gl_ && surface_) gl_->makeCurrent(surface_.get());
        fbo_.reset();
        surface_.reset();
        gl_.reset();
#endif
    }

    void playsEachCodec_data() {
        QTest::addColumn<QString>("file");
        QTest::addColumn<QString>("video");
        QTest::addColumn<QString>("audio");
        QTest::newRow("H.264/AAC in MP4") << media("h264_aac.mp4") << "h264" << "aac";
        QTest::newRow("HEVC 10-bit/AAC in MKV") << media("hevc10_aac.mkv") << "hevc" << "aac";
        QTest::newRow("VP9/Opus in WebM") << media("vp9_opus.webm") << "vp9" << "opus";
        QTest::newRow("AV1 10-bit/Opus in MKV") << media("av1_opus.mkv") << "av1" << "opus";
    }

    void playsEachCodec() {
        QFETCH(QString, file);
        QFETCH(QString, video);
        QFETCH(QString, audio);
        QVERIFY(QFile::exists(file));
        QVERIFY(openAndWaitPlaying(file));
        QTRY_VERIFY_WITH_TIMEOUT(engine_->position() > 0.5, 5000);  // time actually advances
        QTRY_COMPARE_WITH_TIMEOUT(engine_->mediaInfo().videoCodec, video, 5000);
        QTRY_COMPARE_WITH_TIMEOUT(engine_->mediaInfo().audioCodec, audio, 5000);
        QCOMPARE(engine_->mediaInfo().width, 320);
        QCOMPARE(engine_->mediaInfo().height, 240);
        QVERIFY2(qAbs(engine_->duration() - 3.0) < 0.1, qPrintable(QString::number(engine_->duration())));
#ifndef Q_OS_WIN
        verifyPicture(qPrintable(file));
        const yp::MediaInfo info = engine_->mediaInfo();
        qInfo("%s: hwdec %s", qPrintable(info.videoCodec), info.hwdec.isEmpty() ? "no" : qPrintable(info.hwdec));
#endif
    }

    void opensUnicodePath() {
        QTemporaryDir dir;
        const QString path = QDir::toNativeSeparators(dir.filePath(QStringLiteral("тест 視頻 ✓ (1).mp4")));
        QVERIFY(QFile::copy(media("h264_aac.mp4"), path));
        QVERIFY(openAndWaitPlaying(path));
        QTRY_COMPARE_WITH_TIMEOUT(engine_->mediaInfo().path, path, 5000);
        engine_->stop();
        QTRY_COMPARE(engine_->state(), PlaybackState::Idle);  // release the file before dir cleanup
    }

    void reportsUnplayableFiles_data() {
        QTest::addColumn<QString>("file");
        QTest::newRow("not media") << media("not_media.mp4");
        QTest::newRow("missing") << media("does_not_exist.mp4");
    }

    void reportsUnplayableFiles() {
        QFETCH(QString, file);
        QSignalSpy errors(engine_.get(), &yp::IPlaybackEngine::errorOccurred);
        engine_->open(file);
        QTRY_COMPARE_WITH_TIMEOUT(engine_->state(), PlaybackState::Error, kLoadTimeoutMs);
        QCOMPARE(errors.count(), 1);
        QVERIFY(errors.first().first().toString().contains(QFileInfo(file).fileName()));
        // The engine stays usable after an error.
        QVERIFY(openAndWaitPlaying(media("h264_aac.mp4")));
    }

    void pauseSeekEndStopReplay() {
        QVERIFY(openAndWaitPlaying(media("h264_aac.mp4")));
        engine_->pause();
        QTRY_COMPARE(engine_->state(), PlaybackState::Paused);
        engine_->seek(2.0, SeekMode::Exact);
        QTRY_VERIFY_WITH_TIMEOUT(qAbs(engine_->position() - 2.0) < 0.05, 5000);
        engine_->play();
        QTRY_COMPARE_WITH_TIMEOUT(engine_->state(), PlaybackState::Ended, 5000);  // keep-open holds the end
        engine_->play();                                                          // restarts from 0
        QTRY_COMPARE(engine_->state(), PlaybackState::Playing);
        QTRY_VERIFY(engine_->position() < 1.0);
        engine_->stop();
        QTRY_COMPARE(engine_->state(), PlaybackState::Idle);
        engine_->play();  // reopens the last file
        QTRY_COMPARE_WITH_TIMEOUT(engine_->state(), PlaybackState::Playing, kLoadTimeoutMs);
    }

    void volumeAndMute() {
        QSignalSpy volume(engine_.get(), &yp::IPlaybackEngine::volumeChanged);
        engine_->setVolume(0);  // silent while the mute flag is toggled below
        QTRY_COMPARE(engine_->volume(), 0);
        engine_->setVolume(250);  // clamped to 100
        QTRY_COMPARE(engine_->volume(), 100);
        engine_->setVolume(0);
        QTRY_COMPARE(engine_->volume(), 0);
        QVERIFY(volume.count() >= 3);
        QTRY_VERIFY(engine_->isMuted());
        engine_->setMuted(false);
        QTRY_VERIFY(!engine_->isMuted());
        engine_->setMuted(true);
        QTRY_VERIFY(engine_->isMuted());
    }

    // Phase 2 exit criterion: 100 open/close cycles without crashes or resource growth.
    void repeatedOpenStopDoesNotLeak() {
        const QString file = media("h264_aac.mp4");
        const auto cycle = [&] {
            if (!openAndWaitPlaying(file)) return false;
            engine_->stop();
            return QTest::qWaitFor([&] { return engine_->state() == PlaybackState::Idle; }, kLoadTimeoutMs);
        };
        for (int i = 0; i < 5; ++i) QVERIFY(cycle());  // warm-up: decoder/driver pools settle
        const auto handles = handleCount();
        const int threads = threadCount();
        for (int i = 0; i < 100; ++i) QVERIFY2(cycle(), qPrintable(QStringLiteral("cycle %1").arg(i)));
        const auto handleGrowth = static_cast<long>(handleCount()) - static_cast<long>(handles);
        const int threadGrowth = threadCount() - threads;
        qInfo("100 cycles: handle growth %ld, thread growth %d", handleGrowth, threadGrowth);
        QVERIFY2(handleGrowth < 64, qPrintable(QString::number(handleGrowth)));
        QVERIFY2(threadGrowth <= 4, qPrintable(QString::number(threadGrowth)));
    }

    void repeatedEngineLifecycleDoesNotLeak() {
        engine_.reset();
        const auto lifecycle = [&] {
            if (!createEngine() || !openAndWaitPlaying(media("h264_aac.mp4"))) return false;
            engine_.reset();
            return true;
        };
        for (int i = 0; i < 3; ++i) QVERIFY(lifecycle());
        const auto handles = handleCount();
        const int threads = threadCount();
        for (int i = 0; i < 20; ++i) QVERIFY(lifecycle());
        const auto handleGrowth = static_cast<long>(handleCount()) - static_cast<long>(handles);
        const int threadGrowth = threadCount() - threads;
        qInfo("20 engine lifecycles: handle growth %ld, thread growth %d", handleGrowth, threadGrowth);
        QVERIFY2(handleGrowth < 64, qPrintable(QString::number(handleGrowth)));
        QVERIFY2(threadGrowth <= 4, qPrintable(QString::number(threadGrowth)));
        QVERIFY(createEngine());  // leave an engine for cleanup()
    }

    // ---- Phase 5: tracks, subtitles, chapters, adjustments, screenshots, devices

    void listsAndSwitchesTracks() {
        QVERIFY(openAndWaitPlaying(media("multitrack.mkv")));
        QTRY_COMPARE_WITH_TIMEOUT(countTracks(yp::TrackType::Audio), 2, 5000);
        QCOMPARE(countTracks(yp::TrackType::Subtitle), 2);
        QCOMPARE(countTracks(yp::TrackType::Video), 1);
        const int commentary = findTrack(yp::TrackType::Audio, [](const yp::Track& t) { return t.title == "Commentary"; });
        QVERIFY(commentary > 0);
        engine_->selectTrack(yp::TrackType::Audio, commentary);
        QTRY_COMPARE(selectedTrack(yp::TrackType::Audio), commentary);
        engine_->selectTrack(yp::TrackType::Subtitle, 0);
        QTRY_COMPARE(selectedTrack(yp::TrackType::Subtitle), 0);
        const int french = findTrack(yp::TrackType::Subtitle, [](const yp::Track& t) { return t.language == "fre"; });
        engine_->selectTrack(yp::TrackType::Subtitle, french);
        QTRY_COMPARE(selectedTrack(yp::TrackType::Subtitle), french);
    }

    void loadsExternalSubtitlesAndSurvivesMalformedOnes() {
        QVERIFY(openAndWaitPlaying(media("multitrack.mkv")));
        engine_->addSubtitleFile(media("external_rtl.srt"));
        QTRY_VERIFY_WITH_TIMEOUT(findTrack(yp::TrackType::Subtitle, [](const yp::Track& t) { return t.external && t.selected; }) > 0,
                                 5000);
        QSignalSpy errors(engine_.get(), &yp::IPlaybackEngine::errorOccurred);
        const int before = countTracks(yp::TrackType::Subtitle);
        engine_->addSubtitleFile(media("malformed.srt"));
        // Either rejected with a message or loaded as an (empty) track -- never a crash or a stop.
        QTRY_VERIFY_WITH_TIMEOUT(errors.count() > 0 || countTracks(yp::TrackType::Subtitle) > before, 5000);
        QCOMPARE(engine_->state(), PlaybackState::Playing);
        engine_->addSubtitleFile(media("missing.srt"));
        QTRY_VERIFY_WITH_TIMEOUT(!errors.isEmpty() && errors.last().first().toString().contains("missing.srt"), 5000);
    }

    void chaptersAndChapterSeek() {
        QVERIFY(openAndWaitPlaying(media("multitrack.mkv")));
        QTRY_COMPARE_WITH_TIMEOUT(engine_->chapters().size(), 3, 5000);
        QCOMPARE(engine_->chapters().at(1).title, QStringLiteral("Middle"));
        QCOMPARE(engine_->chapters().at(2).time, 4.0);
        engine_->seekChapter(2);
        QTRY_COMPARE_WITH_TIMEOUT(engine_->currentChapter(), 2, 5000);
        QVERIFY(engine_->position() >= 3.9);
    }

    void startPositionSpeedAndDelays() {
        engine_->open(media("multitrack.mkv"), 2.5);  // resume-style start
        QTRY_COMPARE_WITH_TIMEOUT(engine_->state(), PlaybackState::Playing, kLoadTimeoutMs);
        QTRY_VERIFY_WITH_TIMEOUT(engine_->position() >= 2.4, 5000);
        engine_->setSpeed(1.5);
        QTRY_COMPARE(engine_->speed(), 1.5);
        engine_->setSpeed(50.0);  // clamped
        QTRY_COMPARE(engine_->speed(), 4.0);
        engine_->setAudioDelay(0.25);
        QTRY_COMPARE(engine_->audioDelay(), 0.25);
        engine_->setSubtitleDelay(-0.3);
        QTRY_COMPARE(engine_->subtitleDelay(), -0.3);
        engine_->setSpeed(1.0);
        engine_->setAudioDelay(0.0);
        engine_->setSubtitleDelay(0.0);
        QTRY_COMPARE(engine_->speed(), 1.0);
    }

    void frameStepMovesExactlyOneFrame() {
        QVERIFY(openAndWaitPlaying(media("h264_aac.mp4")));  // 30 fps
        engine_->pause();
        engine_->seek(1.0, SeekMode::Exact);
        QTRY_VERIFY_WITH_TIMEOUT(qAbs(engine_->position() - 1.0) < 0.02, 5000);
        engine_->frameStep(false);
        QTRY_VERIFY_WITH_TIMEOUT(qAbs(engine_->position() - (1.0 + 1.0 / 30.0)) < 0.01, 5000);
        QCOMPARE(engine_->state(), PlaybackState::Paused);
        engine_->frameStep(true);
        QTRY_VERIFY_WITH_TIMEOUT(qAbs(engine_->position() - 1.0) < 0.01, 5000);
    }

    void abLoopRepeatsTheSection() {
        QVERIFY(openAndWaitPlaying(media("h264_aac.mp4")));
        engine_->setAbLoop(0.5, 1.0);
        QTest::qWait(2500);  // would reach the 3 s end without the loop
        QVERIFY2(engine_->position() >= 0.4 && engine_->position() <= 1.1, qPrintable(QString::number(engine_->position())));
        QCOMPARE(engine_->state(), PlaybackState::Playing);
        engine_->setAbLoop(-1.0, -1.0);
        QTRY_COMPARE_WITH_TIMEOUT(engine_->state(), PlaybackState::Ended, 5000);
    }

    void screenshotWritesPng() {
        QVERIFY(openAndWaitPlaying(media("h264_aac.mp4")));
        QTemporaryDir dir;
        const QString path = QDir::toNativeSeparators(dir.filePath(QStringLiteral("shot ✓.png")));
        QSignalSpy saved(engine_.get(), &yp::IPlaybackEngine::screenshotSaved);
        engine_->screenshot(path, true);
        QTRY_COMPARE_WITH_TIMEOUT(saved.count(), 1, 5000);
        QCOMPARE(saved.first().first().toString(), path);
        QFile png(path);
        QVERIFY(png.open(QIODevice::ReadOnly));
        QVERIFY(png.read(8).startsWith("\x89PNG"));
    }

    void videoTransformsKeepPlaying() {
        QSignalSpy errors(engine_.get(), &yp::IPlaybackEngine::errorOccurred);
        QVERIFY(openAndWaitPlaying(media("hevc10_aac.mkv")));
        engine_->setAspectOverride(2.35);
        engine_->setRotation(90);
        engine_->setFlip(true, true);  // CPU filter on hardware-decoded frames
        QTest::qWait(700);
        QCOMPARE(engine_->state(), PlaybackState::Playing);
        const double pos = engine_->position();
        QTRY_VERIFY_WITH_TIMEOUT(engine_->position() > pos, 3000);  // still advancing
        engine_->setFlip(false, false);
        engine_->setRotation(0);
        engine_->setAspectOverride(0.0);
        QCOMPARE(errors.count(), 0);
    }

    void audioDevicesAreListed() {
        QTRY_VERIFY_WITH_TIMEOUT(!engine_->audioDevices().isEmpty(), 5000);
        QCOMPARE(engine_->audioDevices().first().name, QStringLiteral("auto"));
        engine_->setAudioDevice(QStringLiteral("auto"));
        QTRY_COMPARE(engine_->audioDevice(), QStringLiteral("auto"));
        engine_->setAudioChannels(QStringLiteral("stereo"));
        QVERIFY(openAndWaitPlaying(media("h264_aac.mp4")));  // plays with a forced layout
        engine_->setAudioChannels(QStringLiteral("auto"));
    }

    // Phase 2 exit criterion (closing while playing < 1 s) and the COM regression guard
    // documented in MpvEngine's constructor.
    void teardownIsFastAndKeepsComApartment() {
        QVERIFY(openAndWaitPlaying(media("h264_aac.mp4")));
        QElapsedTimer timer;
        timer.start();
        engine_.reset();
        const qint64 ms = timer.elapsed();
        qInfo("teardown while playing: %lld ms", ms);
        QVERIFY2(ms < 1000, qPrintable(QString::number(ms)));
#ifdef Q_OS_WIN
        const HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        QCOMPARE(hr, S_FALSE);  // S_OK would mean mpv tore down the UI thread's apartment
        CoUninitialize();
#endif
        QVERIFY(createEngine());
    }

    // ---- Render API (ADR-022)

    // The app's window shows (and its GL context appears) only after files may have been opened.
    void openIsHeldUntilTheRendererExists() {
#ifdef Q_OS_WIN
        QSKIP("render API path: macOS/Linux only (ADR-022)");
#else
        engine_ = std::make_unique<MpvEngine>();
        QVERIFY(engine_->initializeRenderOutput());
        engine_->setMuted(true);
        engine_->open(media("h264_aac.mp4"), 1.0);
        QTest::qWait(500);
        QCOMPARE(engine_->state(), PlaybackState::Idle);  // mpv cannot start video without a renderer
        QVERIFY(attachRenderer());
        QTRY_COMPARE_WITH_TIMEOUT(engine_->state(), PlaybackState::Playing, kLoadTimeoutMs);
        QTRY_VERIFY_WITH_TIMEOUT(engine_->position() >= 0.9, 5000);  // the start position survived
        verifyPicture("after the held open");
#endif
    }

    // The GL context can go away while a file plays (the widget is destroyed or moves to another
    // window): playback goes on, and a new renderer brings the picture back.
    void rendererCanBeReplacedWhilePlaying() {
#ifdef Q_OS_WIN
        QSKIP("render API path: macOS/Linux only (ADR-022)");
#else
        QVERIFY(openAndWaitPlaying(media("multitrack.mkv")));
        verifyPicture("first renderer");
        engine_->destroyRenderContext();
        QVERIFY(render_.isNull());
        const double pos = engine_->position();
        QTRY_VERIFY_WITH_TIMEOUT(engine_->position() > pos + 0.3, 5000);  // still playing
        QCOMPARE(engine_->state(), PlaybackState::Playing);
        QVERIFY(attachRenderer());
        verifyPicture("second renderer");
#endif
    }

    // The real widget (MpvGlWidget), never shown: grabFramebuffer() initializes it and runs
    // initializeGL()/paintGL() offscreen. Then both teardown orders: widget first, engine first.
    void videoWidgetDrawsWithoutBeingShown() {
#ifdef Q_OS_WIN
        QSKIP("render API path: macOS/Linux only (ADR-022)");
#else
        engine_.reset();
        engine_ = std::make_unique<MpvEngine>();
        std::unique_ptr<QWidget> widget(engine_->createVideoWidget(nullptr));
        QVERIFY(widget != nullptr);
        auto* gl = qobject_cast<QOpenGLWidget*>(widget.get());
        QVERIFY(gl != nullptr);
        engine_->setMuted(true);
        widget->resize(320, 240);
        engine_->open(media("h264_aac.mp4"));
        (void)gl->grabFramebuffer();  // initializeGL: creates the renderer, releases the held open()
        QVERIFY2(!widget->isVisible() && widget->windowHandle() == nullptr, "the widget must never become a window");
        QTRY_COMPARE_WITH_TIMEOUT(engine_->state(), PlaybackState::Playing, kLoadTimeoutMs);
        QTRY_VERIFY_WITH_TIMEOUT(engine_->position() > 0.5, 5000);
        const QImage frame = gl->grabFramebuffer();
        qsizetype lit = 0;
        for (int y = 0; y < frame.height(); ++y) {
            for (int x = 0; x < frame.width(); ++x) lit += qGray(frame.pixel(x, y)) > 24 ? 1 : 0;
        }
        QVERIFY2(lit > frame.width() * frame.height() / 2, qPrintable(QString::number(lit)));

        // Orientation (flip_y): the widget shows the paused frame the way mpv's own screenshot of
        // that frame has it, not upside down. testsrc2 is not vertically symmetric.
        engine_->pause();
        QTRY_COMPARE_WITH_TIMEOUT(engine_->state(), PlaybackState::Paused, 5000);
        QTest::qWait(200);
        const QImage shown = gl->grabFramebuffer().convertToFormat(QImage::Format_RGB32).scaled(80, 60);
        QTemporaryDir dir;
        const QString shotPath = dir.filePath(QStringLiteral("frame.png"));
        QSignalSpy saved(engine_.get(), &yp::IPlaybackEngine::screenshotSaved);
        engine_->screenshot(shotPath, false);
        QTRY_COMPARE_WITH_TIMEOUT(saved.count(), 1, 5000);
        const QImage truth = QImage(shotPath).convertToFormat(QImage::Format_RGB32).scaled(80, 60);
        QVERIFY(!truth.isNull());
        const auto distance = [&](bool mirrored) {
            qint64 sum = 0;
            for (int y = 0; y < 60; ++y) {
                for (int x = 0; x < 80; ++x) {
                    sum += qAbs(qGray(shown.pixel(x, mirrored ? 59 - y : y)) - qGray(truth.pixel(x, y)));
                }
            }
            return sum / (80 * 60);
        };
        const qint64 upright = distance(false);
        const qint64 flipped = distance(true);
        qInfo("orientation: mean difference %lld upright, %lld mirrored", upright, flipped);
        QVERIFY2(upright * 3 < flipped, qPrintable(QStringLiteral("%1 vs %2").arg(upright).arg(flipped)));
        engine_->play();

        widget.reset();  // widget (and its GL context) first: frees the renderer, engine plays on
        QTest::qWait(200);
        QCOMPARE(engine_->state(), PlaybackState::Playing);

        std::unique_ptr<QWidget> second(engine_->createVideoWidget(nullptr));
        QVERIFY(second == nullptr);  // mpv is initialized once per engine

        // Engine first (MainWindow's order: its engine member goes before its child widgets).
        // ~MpvEngine frees the renderer through the live widget's context; the widget then only
        // paints black and its own destruction must not touch the engine.
        engine_ = std::make_unique<MpvEngine>();
        widget.reset(engine_->createVideoWidget(nullptr));
        QVERIFY(widget != nullptr);
        gl = qobject_cast<QOpenGLWidget*>(widget.get());
        engine_->setMuted(true);
        widget->resize(320, 240);
        engine_->open(media("h264_aac.mp4"));
        (void)gl->grabFramebuffer();
        QTRY_COMPARE_WITH_TIMEOUT(engine_->state(), PlaybackState::Playing, kLoadTimeoutMs);
        engine_.reset();
        const QImage after = gl->grabFramebuffer();  // paintGL without an engine: black, no crash
        QVERIFY(!after.isNull());
        QCOMPARE(qGray(after.pixel(after.width() / 2, after.height() / 2)), 0);
        widget.reset();
        QVERIFY(createEngine());  // leave an engine for cleanup()
#endif
    }

    void diagnosticsShowTheRenderApi() {
#ifdef Q_OS_WIN
        QSKIP("render API path: macOS/Linux only (ADR-022)");
#else
        QVERIFY(openAndWaitPlaying(media("h264_aac.mp4")));
        QString vo;
        QTRY_VERIFY_WITH_TIMEOUT(
            [&] {
                for (const auto& [label, value] : engine_->diagnostics()) {
                    if (label == QLatin1String("Video output")) vo = value;
                }
                return vo == QLatin1String("libmpv");
            }(),
            5000);
        for (const auto& [label, value] : engine_->diagnostics()) qInfo("  %s: %s", qPrintable(label), qPrintable(value));
#endif
    }
};

#ifdef Q_OS_WIN
QTEST_MAIN(TestMpvEngine)
#else
int main(int argc, char** argv) {
#ifdef Q_OS_MACOS
    // The OpenGL context needs the cocoa platform plugin (offscreen has no OpenGL on macOS). Keep
    // this process a background-only one: no Dock icon, no menu bar, never activated, so a test
    // run can't take focus from whatever the user is doing. No window is ever created.
    qputenv("QT_MAC_DISABLE_FOREGROUND_APPLICATION_TRANSFORM", "1");
    QCoreApplication::setAttribute(Qt::AA_PluginApplication);
#endif
    // The GL profile the app must use too (app/main.cpp, before QApplication). Without it macOS
    // gives a 2.1 legacy context and mpv falls back to videotoolbox-copy (measured, ADR-022).
    MpvEngine::setDefaultSurfaceFormat();
    QApplication app(argc, argv);
    TestMpvEngine test;
    QTEST_SET_MAIN_SOURCE_PATH
    return QTest::qExec(&test, argc, argv);
}
#endif
#include "tst_mpvengine.moc"
