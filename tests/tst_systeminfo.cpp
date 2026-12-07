#include "platform/SystemInfo.h"

#include <QTest>

class TestSystemInfo : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void reportsOsAndCpu() {
        const yp::platform::SystemInfo info = yp::platform::querySystemInfo();
#if defined(Q_OS_WIN)
        QVERIFY(info.os.contains(QStringLiteral("Windows")));
#elif defined(Q_OS_MACOS)
        QVERIFY(info.os.contains(QStringLiteral("macOS")));
#else
        QVERIFY(!info.os.isEmpty());  // the distribution's name, e.g. "Ubuntu 24.04 LTS"
#endif
        QVERIFY(!info.cpu.isEmpty());
        QVERIFY(info.logicalCores > 0);
        // GPUs are not asserted: CI VMs may only expose a software adapter, which is skipped.
        for (const auto& gpu : info.gpus) QVERIFY(!gpu.name.isEmpty());
    }

    void processAgeIsPlausible() {
        const qint64 age = yp::platform::processAgeMs();
        QVERIFY2(age >= 0 && age < qint64{10} * 60 * 1000, qPrintable(QString::number(age)));  // started, < 10 min ago
    }
};

QTEST_GUILESS_MAIN(TestSystemInfo)
#include "tst_systeminfo.moc"
