#include "platform/SystemInfo.h"

#include <QSysInfo>
#include <QThread>

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include <libproc.h>
#include <sys/proc_info.h>
#include <sys/sysctl.h>
#include <sys/time.h>
#include <unistd.h>

#include <array>

namespace yp::platform {
namespace {

QString sysctlString(const char* name) {
    std::array<char, 256> buf{};
    size_t size = buf.size();
    if (sysctlbyname(name, buf.data(), &size, nullptr, 0) != 0 || size == 0) return {};
    return QString::fromUtf8(buf.data()).trimmed();
}

}  // namespace

SystemInfo querySystemInfo() {
    SystemInfo info;
    info.os = QSysInfo::prettyProductName() + QStringLiteral(" (kernel ") + QSysInfo::kernelVersion() + QLatin1Char(')');
    info.cpu = sysctlString("machdep.cpu.brand_string");
    if (info.cpu.isEmpty()) info.cpu = QSysInfo::currentCpuArchitecture();
    info.logicalCores = QThread::idealThreadCount();

    @autoreleasepool {
        NSArray<id<MTLDevice>>* devices = MTLCopyAllDevices();
        for (id<MTLDevice> device in devices) {
            GpuInfo gpu;
            gpu.name = QString::fromNSString(device.name);
            // Apple silicon shares system memory; only discrete GPUs report dedicated VRAM.
            if (!device.hasUnifiedMemory) gpu.dedicatedVideoMemoryMb = device.recommendedMaxWorkingSetSize / (1024ULL * 1024ULL);
            info.gpus.push_back(gpu);
        }
    }
    return info;
}

qint64 processAgeMs() {
    proc_bsdinfo bsd{};
    if (proc_pidinfo(getpid(), PROC_PIDTBSDINFO, 0, &bsd, PROC_PIDTBSDINFO_SIZE) != PROC_PIDTBSDINFO_SIZE) return 0;
    timeval now{};
    gettimeofday(&now, nullptr);
    const auto startUs = static_cast<qint64>(bsd.pbi_start_tvsec) * 1000000 + static_cast<qint64>(bsd.pbi_start_tvusec);
    const auto nowUs = static_cast<qint64>(now.tv_sec) * 1000000 + static_cast<qint64>(now.tv_usec);
    return (nowUs - startUs) / 1000;
}

}  // namespace yp::platform
