#include "app/BenchMode.h"
#include "core/Logging.h"
#include "engine/mpv/MpvEngine.h"
#include "engine/mpv/MpvInfo.h"
#include "platform/SystemInfo.h"
#include "ui/MainWindow.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QIcon>
#include <QLocale>
#include <QSettings>
#include <QTranslator>
#include <QLoggingCategory>
#include <QStandardPaths>
#include <QTimer>

#include <memory>
#ifndef Q_OS_WIN
#include <clocale>
#endif

Q_LOGGING_CATEGORY(lcApp, "yp.app")

namespace {

void logStartup() {
    qCInfo(lcApp).noquote() << "Y-Player" << YP_VERSION << "starting; Qt runtime" << qVersion() << "built with"
                            << QT_VERSION_STR << "; libmpv client API" << yp::mpv::loadedApiVersion();
    const yp::platform::SystemInfo sys = yp::platform::querySystemInfo();
    qCInfo(lcApp).noquote() << "OS:" << sys.os << "| CPU:" << sys.cpu << "|" << sys.logicalCores << "logical cores";
    for (const yp::platform::GpuInfo& gpu : sys.gpus) {
        qCInfo(lcApp).noquote() << "GPU:" << gpu.name << "driver" << gpu.driverVersion << "|"
                                << gpu.dedicatedVideoMemoryMb << "MB dedicated";
    }
}

}  // namespace

int main(int argc, char* argv[]) {
#ifndef Q_OS_WIN
    yp::mpv::MpvEngine::setDefaultSurfaceFormat();  // ADR-022: GL 4.1 core on macOS, before QApplication
#endif
    QApplication app(argc, argv);
#ifndef Q_OS_WIN
    // QApplication applies the user's locale on Unix; mpv_create() refuses to run unless numbers
    // are formatted the C way (a decimal comma would corrupt option values).
    std::setlocale(LC_NUMERIC, "C");
#endif
    QApplication::setApplicationName(QStringLiteral("Y-Player"));
    QApplication::setApplicationVersion(QStringLiteral(YP_VERSION));
    {
        // App icon (scripts/make_icon.py). macOS: the padded Big Sur tile, since this also sets the
        // Dock icon; elsewhere the full-bleed tile at every size the title bar and taskbar ask for.
        QIcon icon;
#ifdef Q_OS_MACOS
        icon.addFile(QStringLiteral(":/icons/y-player-macos.png"));
#else
        for (const int size : {16, 24, 32, 48, 64, 128, 256, 512}) {
            icon.addFile(QStringLiteral(":/icons/hicolor/%1x%1/apps/y-player.png").arg(size), QSize(size, size));
        }
#endif
        QApplication::setWindowIcon(icon);
    }
#ifdef NDEBUG
    QLoggingCategory::setFilterRules(QStringLiteral("yp.*.debug=false"));  // QT_LOGGING_RULES still overrides
#endif

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Y-Player video player"));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument(QStringLiteral("file"), QStringLiteral("Media file to play."));
    const QCommandLineOption benchReport(QStringLiteral("bench-report"),
                                         QStringLiteral("Benchmark FILE, write JSON metrics here, then exit."),
                                         QStringLiteral("path"));
    const QCommandLineOption benchPlay(QStringLiteral("bench-play"), QStringLiteral("Measured playback seconds."),
                                       QStringLiteral("seconds"), QStringLiteral("12"));
    const QCommandLineOption benchWarmup(QStringLiteral("bench-warmup"),
                                         QStringLiteral("Seconds after the first frame before measuring."),
                                         QStringLiteral("seconds"), QStringLiteral("3"));
    parser.addOptions({benchReport, benchPlay, benchWarmup});
    parser.process(app);
    const QStringList files = parser.positionalArguments();

    // Everything Y-Player stores stays on this machine (ADR-014): %LOCALAPPDATA%\Y-Player on Windows,
    // ~/Library/Application Support/Y-Player on macOS, ~/.local/share/Y-Player on Linux.
    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    QDir().mkpath(dataDir);
    const QString logDir = dataDir + QStringLiteral("/logs");
    const bool fileLogging = yp::log::install({.directory = logDir});
    logStartup();
    if (!fileLogging) qCWarning(lcApp).noquote() << "file logging unavailable in" << logDir;
    if (!yp::mpv::loadedApiMatchesHeaders()) {
        qCCritical(lcApp).noquote() << "libmpv API mismatch: loaded" << yp::mpv::loadedApiVersion();
    }

    // Interface language (Settings > General); "system" follows the OS language. Untranslated strings
    // fall back to English. Read before any window exists so every string is translated.
    QTranslator translator;
    {
        const QSettings stored(dataDir + QStringLiteral("/settings.ini"), QSettings::IniFormat);
        const QString language = stored.value(QStringLiteral("general/language"), QStringLiteral("system")).toString();
        const QLocale locale = language == QLatin1String("system") ? QLocale::system() : QLocale(language);
        if (translator.load(locale, QStringLiteral("yplayer"), QStringLiteral("_"), QStringLiteral(":/i18n"))) {
            QApplication::installTranslator(&translator);
        }
    }

#ifdef Q_OS_WIN
    const QString aboutText =
        QApplication::translate("About",
                                "<h3>Y-Player %1</h3><p>A fast, hardware-accelerated video player for Windows.</p>"
                                "<p>Built with Qt %2 and libmpv (client API %3).<br>"
                                "Licensed under the GNU GPL, version 3 or later.</p>");
#else
    const QString aboutText =
        QApplication::translate("About",
                                "<h3>Y-Player %1</h3><p>A fast, hardware-accelerated video player.</p>"
                                "<p>Built with Qt %2 and libmpv (client API %3).<br>"
                                "Licensed under the GNU GPL, version 3 or later.</p>");
#endif
    // Credit: a separate string so the translated texts above stay byte-identical. Personal site only:
    // never a repository link or an e-mail address in the app.
    const QString credit = QApplication::translate(
        "About", "<p>Designed and built by <a href=\"https://ybz.vercel.app\">Yassine Ben Zriouil</a>.</p>");
    const QString about =
        aboutText.arg(QStringLiteral(YP_VERSION), QString::fromLatin1(qVersion()), yp::mpv::loadedApiVersion()) +
        credit;
    yp::ui::MainWindow window(std::make_unique<yp::mpv::MpvEngine>(), about, dataDir);
    // Created before show() so the bench sees the window's first expose (startup time).
    yp::app::BenchRun* bench = nullptr;
    if (parser.isSet(benchReport)) {
        window.setBenchmarkMode();
        bench = new yp::app::BenchRun(window, {.reportPath = parser.value(benchReport),
                                               .file = files.value(0),
                                               .warmupSeconds = parser.value(benchWarmup).toInt(),
                                               .playSeconds = parser.value(benchPlay).toInt()});  // owned by window
    }
    window.show();

    if (bench != nullptr) {
        QTimer::singleShot(0, bench, &yp::app::BenchRun::start);
    } else if (!files.isEmpty()) {
        QTimer::singleShot(0, &window, [&window, files] { window.openFiles(files); });
    }

    const int rc = QApplication::exec();
    qCInfo(lcApp) << "exiting with code" << rc;
    yp::log::shutdown();
    return rc;
}
