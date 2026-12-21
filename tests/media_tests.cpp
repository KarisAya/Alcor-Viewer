#include "canvas/canvas.h"
#include "ui/mainwindow.h"
#include <QLabel>
#include <QMenu>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QToolBar>
#include <QtTest>

namespace {
QString sample(const QString &name) { return QDir(ALCOR_FIXTURES).absoluteFilePath(name); }
constexpr auto budget = 192 * ImageQueue::MiB;
}

class MediaTests : public QObject {
    Q_OBJECT
private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName("AlcorTests");
        QCoreApplication::setApplicationName("AlcorMediaTest");
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QVERIFY(settings.isValid());
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settings.path());
    }

    void formats_data()
    {
        QTest::addColumn<QString>("extension");
        for (const auto ext : {"gif", "webp", "avif"})
            QTest::newRow(ext) << QString::fromLatin1(ext);
    }

    void formats()
    {
        QFETCH(QString, extension);
        for (bool animated : {false, true}) {
            const auto path = sample((animated ? "animated." : "still.") + extension);
            const auto file = FileStamp::read(path);
            const auto first = ImageQueue::decode(file, {}, budget);
            QVERIFY2(first.full(), qPrintable(first.error));
            QCOMPARE(first.original, QSize(16, 16));
            QCOMPARE(first.animated(), animated);
            QCOMPARE(first.frameCount, animated ? 2 : 1);
            QVERIFY(first.pixels.pixelColor(8, 8).red() > 180);
            const auto small = ImageQueue::decode(file, {1, 1}, 100);
            QVERIFY(small.pixels.isNull());
            QVERIFY(small.error.contains(QStringLiteral("上限")));
            if (!animated)
                continue;
            auto stream = FrameReader::open(file, budget);
            const auto a = stream->next();
            const auto b = stream->next();
            QVERIFY2(!b.pixels.isNull(), qPrintable(b.error));
            QVERIFY(b.pixels.pixelColor(8, 8).blue() > 180);
            QVERIFY(a.pixels.pixelColor(8, 8).red() > 180);
            QVERIFY(a.delayMs >= 100 && a.delayMs <= 150);
            QVERIFY(stream->rewind());
            const auto loop = stream->next();
            QCOMPARE(loop.pixels, a.pixels);
            QCOMPARE(loop.delayMs, a.delayMs);
            QCOMPARE(stream->next().pixels, b.pixels);
        }
    }

    void finiteLoops_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<int>("plays");
        QTest::newRow("no loop") << QStringLiteral("once.gif") << 1;
        QTest::newRow("two plays") << QStringLiteral("finite.webp") << 2;
    }

    void finiteLoops()
    {
        QFETCH(QString, name);
        QFETCH(int, plays);
        const auto file = FileStamp::read(sample(name));
        const auto first = ImageQueue::decode(file, {}, budget);
        QCOMPARE(first.repeats, plays - 1);
        Animation player;
        QSignalSpy frames(&player, &Animation::frameReady);
        QSignalSpy errors(&player, &Animation::failed);
        player.start(file, first, budget);
        QTRY_VERIFY_WITH_TIMEOUT(!player.playing(), 3500);
        QCOMPARE(errors.size(), 0);
        QCOMPARE(frames.size(), plays * 2 - 1);
        QVERIFY(player.currentImage().pixelColor(8, 8).blue() > 180);
        player.toggle();
        QVERIFY(player.playing());
        QVERIFY(player.currentImage().pixelColor(8, 8).red() > 180);
        player.stop();
        QVERIFY(player.currentImage().isNull());
    }

    void modeSwitch_data() { formats_data(); }
    void modeSwitch()
    {
        QFETCH(QString, extension);
        MainWindow window;
        window.show();
        auto toolbar = window.findChild<QToolBar *>("tools");
        QAction *toggle = nullptr;
        for (auto menu : window.findChildren<QMenu *>())
            for (auto action : menu->actions())
                if (action->objectName() == "test.modes") toggle = action;
        auto play = window.findChild<QAction *>("animation.toggle");
        auto videoPlay = window.findChild<QAction *>("video.toggle");
        auto canvas = window.findChild<Canvas *>();
        QVERIFY(toolbar);
        QVERIFY(toggle);
        QVERIFY(play && videoPlay && canvas);
        QCOMPARE(videoPlay->shortcut(), play->shortcut());
        toggle->setChecked(true);
        const auto command = [toolbar](const QString &id) -> QAction * {
            for (auto action : toolbar->actions())
                if (action->objectName() == id) return action;
            return nullptr;
        };
        auto still = command("test.modes.still");
        auto motion = command("test.modes.motion");
        auto video = command("test.modes.video");
        QVERIFY(still && motion && video);
        window.open(sample("still." + extension));
        QTRY_VERIFY(window.media().isImage());
        QVERIFY(still->isVisible() && !motion->isVisible() && !video->isVisible());
        QVERIFY(!play->isVisible() && !videoPlay->isEnabled());
        QVERIFY(!play->isEnabled());
        window.open(sample("animated." + extension));
        QTRY_VERIFY(window.media().isAnimation());
        QVERIFY(!window.media().isImage() && !window.media().isVideo());
        QVERIFY(!still->isVisible() && motion->isVisible() && !video->isVisible());
        QVERIFY(play->isVisible() && play->isEnabled() && !videoPlay->isEnabled());
        QVERIFY(window.media().playing);
        QTest::keyClick(canvas, Qt::Key_Space);
        QVERIFY(!window.media().playing && !still->isVisible() && motion->isVisible());
        canvas->zoom(1.4);
        const auto view = window.media().mediaToView;
        const auto snapshot = [motion] {
            qApp->setProperty("probeFrame", {});
            motion->trigger();
            return qApp->property("probeFrame").value<QImage>();
        };
        const auto first = snapshot();
        QCOMPARE(first.size(), QSize(16, 16));
        QTest::qWait(180);
        QCOMPARE(snapshot(), first);
        play->trigger();
        QTRY_VERIFY_WITH_TIMEOUT(snapshot() != first, 2500);
        QCOMPARE(window.media().mediaToView, view);
        window.open(sample("animated.gif"));
        QTRY_VERIFY(window.media().isAnimation());
        window.open(sample("still.webp"));
        QTRY_VERIFY(window.media().isImage());
        QTest::qWait(220);
        QVERIFY(!window.media().playing && !motion->isVisible() && still->isVisible());
        QCOMPARE(window.media().filePath, sample("still.webp"));
        toggle->setChecked(false);
    }

    void stillOnlyPlugin()
    {
        MainWindow window;
        window.show();
        QAction *toggle = nullptr;
        for (auto menu : window.findChildren<QMenu *>())
            for (auto action : menu->actions())
                if (action->objectName() == "test.static") toggle = action;
        QVERIFY(toggle);
        toggle->setChecked(true);
        window.open(sample("still.gif"));
        QTRY_VERIFY(window.media().isImage());
        auto toolbar = window.findChild<QToolBar *>("tools");
        QVERIFY(toolbar);
        QAction *start = nullptr;
        for (auto action : toolbar->actions())
            if (action->objectName() == "test.static.start") start = action;
        QVERIFY(start && start->isVisible());
        start->trigger();
        QCOMPARE(qApp->property("stillProbe").toString(), "started");
        window.open(sample("animated.gif"));
        QTRY_VERIFY(window.media().isAnimation());
        QVERIFY(!start->isVisible() && !start->isEnabled());
        auto play = window.findChild<QAction *>("animation.toggle");
        auto label = window.findChild<QLabel *>("format");
        QVERIFY(play && label);
        QCOMPARE(label->text(), QStringLiteral("GIF 动图"));
        play->trigger();
        QVERIFY(!window.media().playing && window.media().isAnimation());
        QCOMPARE(qApp->property("stillProbe").toString(), "cleared");
        window.open(sample("still.webp"));
        QTRY_VERIFY(window.media().isImage());
        QVERIFY(start->isVisible() && start->isEnabled());
        QCOMPARE(label->text(), "WEBP");
        QCOMPARE(qApp->property("stillProbe").toString(), "ready");
        toggle->setChecked(false);
    }

    void changedDuringPlayback()
    {
        QTemporaryDir directory;
        const auto path = directory.filePath("changed.gif");
        QVERIFY(QFile::copy(sample("animated.gif"), path));
        const auto file = FileStamp::read(path);
        const auto first = ImageQueue::decode(file, {}, budget);
        QVERIFY(first.animated());
        Animation player;
        QSignalSpy errors(&player, &Animation::failed);
        player.start(file, first, budget);
        QSignalSpy frames(&player, &Animation::frameReady);
        QTRY_VERIFY(!frames.isEmpty());
        QVERIFY(QFile::remove(path));
        QTRY_COMPARE_WITH_TIMEOUT(errors.size(), 1, 2500);
        QVERIFY(!player.playing() && player.currentImage().isNull());
    }

    void videoSwitch()
    {
        MainWindow window;
        window.show();
        auto play = window.findChild<QAction *>("animation.toggle");
        auto video = window.findChild<QAction *>("video.toggle");
        QVERIFY(play && video);
        window.open(sample("animated.gif"));
        QTRY_VERIFY(window.media().isAnimation());
        window.open(sample("clip.mp4"));
        QTRY_VERIFY_WITH_TIMEOUT(window.media().isVideo(), 8000);
        QVERIFY(!window.media().isAnimation() && !window.media().isImage());
        QVERIFY(video->isEnabled() && !play->isVisible());
        window.open(sample("animated.webp"));
        QTRY_VERIFY(window.media().isAnimation());
        QTest::qWait(300);
        QVERIFY(window.media().isAnimation() && window.media().playing);
        QVERIFY(!video->isEnabled() && play->isVisible());
    }

    void corruptAndRenamed()
    {
        QTemporaryDir tmp;
        const auto file = tmp.filePath(QStringLiteral("测试 动图.GIF"));
        QVERIFY(QFile::copy(sample("still.webp"), file));
        const auto decoded = ImageQueue::decode(FileStamp::read(file), {}, budget);
        QVERIFY(decoded.full() && !decoded.animated());
        for (const auto ext : {"avif", "webp", "gif"}) {
            QFile source(sample(QStringLiteral("animated.") + ext));
            QVERIFY(source.open(QIODevice::ReadOnly));
            QFile broken(tmp.filePath(QStringLiteral("broken.") + ext));
            QVERIFY(broken.open(QIODevice::WriteOnly));
            broken.write(source.read(20));
            broken.close();
            const auto result = ImageQueue::decode(FileStamp::read(broken.fileName()), {}, budget);
            QVERIFY(result.pixels.isNull() && !result.error.isEmpty());
        }
    }

    void localSamples()
    {
        QDir media(sample("../media"));
        if (!media.exists("100million_token.avif") || !media.exists("angry_fish.gif") || !media.exists("tech_stack_tower.webp"))
            QSKIP("Optional local samples are not installed");
        MainWindow window;
        window.show();
        window.open(media.absoluteFilePath("100million_token.avif"));
        QTRY_VERIFY(window.media().isImage());
        QCOMPARE(window.media().pixelSize, QSize(480, 270));
        const auto fish = media.absoluteFilePath("angry_fish.gif");
        window.open(fish);
        QTRY_VERIFY(window.media().isAnimation());
        QCOMPARE(window.media().pixelSize, QSize(300, 300));
        const auto stamp = FileStamp::read(fish);
        auto reader = FrameReader::open(stamp, budget);
        QImage last;
        int changes = 0;
        for (int i = 0; i < 101; ++i) {
            auto frame = reader->next();
            QCOMPARE(frame.count, 101);
            QVERIFY(!frame.pixels.isNull());
            if (!last.isNull() && frame.pixels != last) ++changes;
            last = frame.pixels;
        }
        QVERIFY(changes > 1);
        window.open(media.absoluteFilePath("tech_stack_tower.webp"));
        QTRY_VERIFY(window.media().isImage());
        QCOMPARE(window.media().pixelSize, QSize(1105, 1761));
    }
private:
    QTemporaryDir settings;
};

QTEST_MAIN(MediaTests)
#include "media_tests.moc"
