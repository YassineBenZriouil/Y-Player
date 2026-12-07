#include "platform/FileAssociations.h"

#include <QDir>
#include <QFile>
#include <QMimeDatabase>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>

namespace yp::platform {
namespace {

const QString kDesktopId = QStringLiteral("y-player.desktop");
constexpr int kXdgTimeoutMs = 5000;

// freedesktop.org MIME type for an extension, from the shared-mime-info database Qt reads.
QString mimeFor(const QString& ext) {
    const QMimeType type = QMimeDatabase().mimeTypeForFile(QStringLiteral("file.") + ext, QMimeDatabase::MatchExtension);
    return type.isValid() && !type.isDefault() ? type.name() : QString();
}

QStringList mimesFor(const QStringList& extensions) {
    QStringList mimes;
    for (const QString& ext : extensions) {
        const QString mime = mimeFor(ext);
        if (!mime.isEmpty() && !mimes.contains(mime)) mimes << mime;
    }
    return mimes;
}

bool runXdgMime(const QStringList& args, QString* output = nullptr) {
    QProcess p;
    p.start(QStringLiteral("xdg-mime"), args);
    if (!p.waitForFinished(kXdgTimeoutMs) || p.exitStatus() != QProcess::NormalExit || p.exitCode() != 0) return false;
    if (output) *output = QString::fromUtf8(p.readAllStandardOutput()).trimmed();
    return true;
}

QString applicationsDir() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/applications");
}

// Desktop entry so file managers list Y-Player under "Open With" for the given MIME types.
bool writeDesktopFile(const QString& exePath, const QStringList& mimes) {
    QDir().mkpath(applicationsDir());
    QSaveFile f(applicationsDir() + QLatin1Char('/') + kDesktopId);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) return false;
    QString exec = exePath;
    exec.replace(QLatin1Char('\\'), QStringLiteral("\\\\")).replace(QLatin1Char('"'), QStringLiteral("\\\""));
    const QString entry = QStringLiteral("[Desktop Entry]\n"
                                         "Type=Application\n"
                                         "Name=Y-Player\n"
                                         "GenericName=Video Player\n"
                                         "Comment=Play video and audio files\n"
                                         "Exec=\"%1\" %F\n"
                                         "Icon=y-player\n"
                                         "Terminal=false\n"
                                         "Categories=AudioVideo;Video;Player;\n"
                                         "MimeType=%2;\n")
                              .arg(exec, mimes.join(QLatin1Char(';')));
    f.write(entry.toUtf8());
    return f.commit();
}

}  // namespace

QStringList registeredExtensions() {
    QStringList found;
    for (const QString& ext : associableExtensions()) {
        const QString mime = mimeFor(ext);
        QString handler;
        if (!mime.isEmpty() && runXdgMime({QStringLiteral("query"), QStringLiteral("default"), mime}, &handler) &&
            handler == kDesktopId) {
            found << ext;
        }
    }
    return found;
}

bool registerExtensions(const QStringList& extensions, const QString& exePath, QString* error) {
    QStringList wanted;
    for (const QString& ext : extensions) {
        if (associableExtensions().contains(ext)) wanted << ext;  // only the formats we actually play
    }
    if (!writeDesktopFile(exePath, mimesFor(associableExtensions()))) {
        if (error) *error = QStringLiteral("the desktop entry could not be written");
        return false;
    }
    const QStringList mimes = mimesFor(wanted);
    if (mimes.isEmpty()) return true;
    if (!runXdgMime(QStringList{QStringLiteral("default"), kDesktopId} + mimes)) {
        if (error) *error = QStringLiteral("xdg-mime failed (is xdg-utils installed?)");
        return false;
    }
    return true;
}

bool unregisterExtensions(const QStringList& extensions, QString* error) {
    // xdg-mime cannot unset a default, so drop our lines from [Default Applications] in mimeapps.list.
    const QString path =
        QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/mimeapps.list");
    QFile in(path);
    if (!in.exists()) return true;
    if (!in.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (error) *error = QStringLiteral("mimeapps.list could not be read");
        return false;
    }
    const QStringList mimes = mimesFor(extensions);
    QStringList out;
    bool inDefaults = false;
    bool changed = false;
    for (const QString& line : QString::fromUtf8(in.readAll()).split(QLatin1Char('\n'))) {
        const QString t = line.trimmed();
        if (t.startsWith(QLatin1Char('['))) inDefaults = t == QLatin1String("[Default Applications]");
        const qsizetype eq = t.indexOf(QLatin1Char('='));
        if (inDefaults && eq > 0 && mimes.contains(t.left(eq).trimmed())) {
            QStringList apps = t.mid(eq + 1).split(QLatin1Char(';'), Qt::SkipEmptyParts);
            if (apps.removeAll(kDesktopId) > 0) {
                changed = true;
                if (apps.isEmpty()) continue;
                out << t.left(eq + 1) + apps.join(QLatin1Char(';')) + QLatin1Char(';');
                continue;
            }
        }
        out << line;
    }
    in.close();
    if (!changed) return true;
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text) || f.write(out.join(QLatin1Char('\n')).toUtf8()) < 0 || !f.commit()) {
        if (error) *error = QStringLiteral("mimeapps.list could not be written");
        return false;
    }
    return true;
}

bool hasDefaultAppsSettings() { return false; }

void openDefaultAppsSettings() {}

}  // namespace yp::platform
