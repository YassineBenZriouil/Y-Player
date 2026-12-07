#include "platform/SystemInfo.h"

#include <QDir>
#include <QFile>
#include <QHash>
#include <QRegularExpression>
#include <QSysInfo>
#include <QThread>

#include <ctime>
#include <unistd.h>

namespace yp::platform {
namespace {

// /proc and /sys files report size 0, so read until EOF rather than by size.
QByteArray readAll(const QString& path) {
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

QString trimmedText(const QString& path) { return QString::fromUtf8(readAll(path)).trimmed(); }

// First "key : value" line of /proc/cpuinfo for any of the keys (x86: model name; Arm: Hardware/Model).
QString cpuName() {
    const QStringList lines = QString::fromUtf8(readAll(QStringLiteral("/proc/cpuinfo"))).split(QLatin1Char('\n'));
    for (const char* key : {"model name", "Hardware", "Model", "cpu model"}) {
        for (const QString& line : lines) {
            const qsizetype colon = line.indexOf(QLatin1Char(':'));
            if (colon > 0 && line.left(colon).trimmed() == QLatin1String(key)) {
                const QString value = line.mid(colon + 1).trimmed();
                if (!value.isEmpty()) return value;
            }
        }
    }
    return {};
}

QHash<QString, QString> uevent(const QString& path) {
    QHash<QString, QString> values;
    for (const QString& line : QString::fromUtf8(readAll(path)).split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
        const qsizetype eq = line.indexOf(QLatin1Char('='));
        if (eq > 0) values.insert(line.left(eq), line.mid(eq + 1));
    }
    return values;
}

QString vendorName(const QString& pciVendor) {
    const QString v = pciVendor.toLower();
    if (v == QLatin1String("10de")) return QStringLiteral("NVIDIA");
    if (v == QLatin1String("1002")) return QStringLiteral("AMD");
    if (v == QLatin1String("8086")) return QStringLiteral("Intel");
    return {};
}

// Best effort without libdrm/libpci: one entry per DRM card with its kernel driver and PCI id.
// Marketing names would need the pci.ids database, which is not guaranteed to be installed.
QList<GpuInfo> drmGpus() {
    QList<GpuInfo> gpus;
    const QDir drm(QStringLiteral("/sys/class/drm"));
    static const QRegularExpression card(QStringLiteral(R"(^card\d+$)"));
    for (const QString& entry : drm.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
        if (!card.match(entry).hasMatch()) continue;  // skip connectors such as card0-HDMI-A-1
        const QString device = drm.filePath(entry) + QStringLiteral("/device");
        const QHash<QString, QString> ev = uevent(device + QStringLiteral("/uevent"));
        const QString driver = ev.value(QStringLiteral("DRIVER"));
        // Firmware framebuffers and virtual KMS are not GPUs (like DXGI's software adapter on Windows).
        if (driver.isEmpty() || driver == QLatin1String("simpledrm") || driver == QLatin1String("vkms") ||
            driver == QLatin1String("efifb")) {
            continue;
        }
        GpuInfo gpu;
        const QString pciId = ev.value(QStringLiteral("PCI_ID"));  // "VVVV:DDDD"
        const QString vendor = vendorName(pciId.section(QLatin1Char(':'), 0, 0));
        gpu.name = (vendor.isEmpty() ? QString() : vendor + QLatin1Char(' ')) + QStringLiteral("GPU (") + driver +
                   (pciId.isEmpty() ? QString() : QStringLiteral(", ") + pciId.toLower()) + QLatin1Char(')');
        gpu.driverVersion = trimmedText(QStringLiteral("/sys/module/%1/version").arg(driver));
        const quint64 vram = trimmedText(device + QStringLiteral("/mem_info_vram_total")).toULongLong();  // amdgpu only
        gpu.dedicatedVideoMemoryMb = vram / (1024ULL * 1024ULL);
        gpus.push_back(gpu);
    }
    return gpus;
}

}  // namespace

SystemInfo querySystemInfo() {
    SystemInfo info;
    info.os = QSysInfo::prettyProductName() + QStringLiteral(" (kernel ") + QSysInfo::kernelVersion() + QLatin1Char(')');
    info.cpu = cpuName();
    if (info.cpu.isEmpty()) info.cpu = QSysInfo::currentCpuArchitecture();
    info.logicalCores = QThread::idealThreadCount();
    info.gpus = drmGpus();
    return info;
}

qint64 processAgeMs() {
    // Field 22 of /proc/self/stat is the start time in clock ticks since boot. The command name
    // (field 2) may contain spaces, so count fields from the closing parenthesis.
    const QByteArray stat = readAll(QStringLiteral("/proc/self/stat"));
    const qsizetype close = stat.lastIndexOf(')');
    if (close < 0) return 0;
    const QList<QByteArray> fields = stat.mid(close + 2).split(' ');  // starts at field 3
    constexpr qsizetype kStartTime = 22 - 3;
    if (fields.size() <= kStartTime) return 0;
    const long ticksPerSecond = sysconf(_SC_CLK_TCK);
    if (ticksPerSecond <= 0) return 0;
    const qint64 startMs = fields.at(kStartTime).toLongLong() * 1000 / ticksPerSecond;
    timespec now{};
#ifdef CLOCK_BOOTTIME
    clock_gettime(CLOCK_BOOTTIME, &now);  // same clock as the start time (includes suspend)
#else
    clock_gettime(CLOCK_MONOTONIC, &now);
#endif
    const qint64 nowMs = static_cast<qint64>(now.tv_sec) * 1000 + now.tv_nsec / 1000000;
    return nowMs - startMs;
}

}  // namespace yp::platform
