#pragma once

#include <QList>
#include <QString>

namespace yp::platform {

struct GpuInfo {
    QString name;
    QString driverVersion;               // empty when the platform does not report one
    quint64 dedicatedVideoMemoryMb = 0;  // 0 for unified memory or when unknown
};

struct SystemInfo {
    QString os;
    QString cpu;  // never empty: falls back to the CPU architecture
    int logicalCores = 0;
    QList<GpuInfo> gpus;  // hardware adapters only (software rasterizers are skipped); may be empty
};

SystemInfo querySystemInfo();

// Milliseconds since this process was created (startup/first-frame timing).
qint64 processAgeMs();

}  // namespace yp::platform
