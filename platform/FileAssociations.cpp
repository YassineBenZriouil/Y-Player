#include "platform/FileAssociations.h"

// Shared by every platform implementation (platform/<os>/FileAssociations.*).

namespace yp::platform {

QStringList associableExtensions() {
    return {QStringLiteral("mp4"),  QStringLiteral("m4v"),  QStringLiteral("mkv"),  QStringLiteral("webm"),
            QStringLiteral("mov"),  QStringLiteral("avi"),  QStringLiteral("wmv"),  QStringLiteral("flv"),
            QStringLiteral("ts"),   QStringLiteral("m2ts"), QStringLiteral("mts"),  QStringLiteral("mpg"),
            QStringLiteral("mpeg"), QStringLiteral("vob"),  QStringLiteral("ogv"),  QStringLiteral("3gp"),
            QStringLiteral("mp3"),  QStringLiteral("flac"), QStringLiteral("m4a"),  QStringLiteral("opus"),
            QStringLiteral("ogg"),  QStringLiteral("wav"),  QStringLiteral("m3u"),  QStringLiteral("m3u8"),
            QStringLiteral("pls")};
}

}  // namespace yp::platform
