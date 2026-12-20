#include "ui/mainwindow.h"
#include "canvas/canvas.h"
#include "media/playback.h"
#include <QApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QImage>
#include <QMediaPlayer>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QSlider>
#include <algorithm>
#include <ctime>
#ifdef Q_OS_WIN
#include <qt_windows.h>
#include <psapi.h>
#endif

namespace {
qint64 rssKiB()
{
#ifdef Q_OS_WIN
    PROCESS_MEMORY_COUNTERS counters{};
    if (GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters)))
        return qint64(counters.WorkingSetSize / 1024);
#endif
    return -1;
}

double processSeconds()
{
#ifdef Q_OS_WIN
    FILETIME created{}, exited{}, kernel{}, user{};
    if (GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user)) {
        auto seconds = [](FILETIME value) { return ((quint64(value.dwHighDateTime) << 32) | value.dwLowDateTime) / 1e7; };
        return seconds(kernel) + seconds(user);
    }
#endif
    return double(std::clock()) / CLOCKS_PER_SEC;
}
}

class Benchmarks final : public QObject {
    Q_OBJECT
private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName("AlcorViewerTests");
        QCoreApplication::setApplicationName("Benchmarks");
        qInfo() << QSysInfo::prettyProductName() << QSysInfo::currentCpuArchitecture()
                << qVersion() << QGuiApplication::platformName();
    }
    void cachedBrowsing()
    {
        QTemporaryDir temp;
        const auto a = temp.filePath("1.jpg"), b = temp.filePath("2.jpg");
        QImage pixels(1920, 1080, QImage::Format_RGB32);
        pixels.fill(Qt::darkCyan);
        QVERIFY(pixels.save(a));
        pixels.fill(Qt::darkBlue);
        QVERIFY(pixels.save(b));
        MainWindow window;
        window.resize(1024, 720);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto canvas = window.findChild<Canvas *>();
        auto next = window.findChild<QAction *>("media.next");
        window.open(a);
        QTRY_VERIFY(window.media().ready && next->isEnabled());
        QTest::keyClick(&window, Qt::Key_Right);
        QTRY_VERIFY(window.media().ready && window.media().filePath == b);
        QTest::qWait(200);
        QList<double> times;
        QElapsedTimer timer;
        for (int i = 0; i < 1000; ++i) {
            timer.start();
            QTest::keyClick(&window, i % 2 == 0 ? Qt::Key_Left : Qt::Key_Right);
            QVERIFY(window.media().ready);
            QCOMPARE(window.media().filePath, i % 2 == 0 ? a : b);
            QApplication::processEvents();
            canvas->repaint();
            times.append(timer.nsecsElapsed() / 1e6);
            if (i % 250 == 249) {
                QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
                qInfo() << "switches" << i + 1 << "working set (KiB)" << rssKiB();
            }
        }
        std::sort(times.begin(), times.end());
        qInfo() << "cached 1000, median / p95 ms" << times.at(499) << times.at(949);
        if (qEnvironmentVariableIsSet("ALCOR_BENCH_IDLE")) {
            const auto cpu = processSeconds();
            timer.start();
            QEventLoop loop;
            QTimer::singleShot(60000, Qt::PreciseTimer, &loop, &QEventLoop::quit);
            loop.exec();
            qInfo() << "idle seconds, one-core CPU percent" << timer.elapsed() / 1000.0
                    << (processSeconds() - cpu) * 100000.0 / timer.elapsed();
        }
    }
    void longVideo()
    {
        const auto path = qEnvironmentVariable("ALCOR_BENCH_VIDEO");
        if (path.isEmpty())
            QSKIP("Set ALCOR_BENCH_VIDEO to a 60 s, 24 FPS local clip");
        MainWindow window;
        window.resize(1050, 720);
        window.show();
        auto playback = window.findChild<Playback *>();
        auto volume = window.findChild<QSlider *>("volume");
        volume->setValue(0);
        int frames = 0;
        qint64 first = -1, last = -1, maxGap = 0;
        connect(playback, &Playback::frameReady, this, [&](const QVideoFrame &frame, QSize) {
            const auto ts = frame.startTime();
            if (!frames)
                first = ts;
            if (last >= 0)
                maxGap = std::max(maxGap, ts - last);
            last = ts;
            ++frames;
        });
        const auto cpu = processSeconds();
        QElapsedTimer elapsed;
        elapsed.start();
        window.open(path);
        QTRY_VERIFY_WITH_TIMEOUT(window.media().ready, 10000);
        QTRY_VERIFY_WITH_TIMEOUT(playback->player() && playback->player()->mediaStatus() == QMediaPlayer::EndOfMedia, 80000);
        qInfo() << "frames, first/last pts and largest gap (us)" << frames << first << last << maxGap;
        qInfo() << "elapsed ms, one-core CPU percent" << elapsed.elapsed() << (processSeconds() - cpu) * 100000.0 / elapsed.elapsed();
    }
};
QTEST_MAIN(Benchmarks)
#include "benchmarks.moc"
