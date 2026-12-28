#include "canvas/canvas.h"
#include "files/directoryindex.h"
#include "files/files.h"
#include "plugins/manifest.h"
#include "plugins/registration.h"
#include "ui/window/mainwindow.h"
#include <QLabel>
#include <QMenu>
#include <QSemaphore>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QToolBar>
#include <QtTest>
#include <utility>

// Keep incomplete fixture sets visible as failures.
#define REQUIRE_MEDIA_FIXTURES() \
    do { \
        if (!QDir(ALCOR_FIXTURES).exists()) \
            QSKIP("Set ALCOR_FIXTURES to the media fixture directory."); \
    } while (false)

namespace {
QString sample(const QString &name)
{
    return QDir(ALCOR_FIXTURES).absoluteFilePath(name);
}
constexpr auto budget = 192 * ImageQueue::MiB;

QAction *findAction(const QList<QAction *> &actions, const QString &name)
{
    for (auto action : actions)
        if (action->objectName() == name)
            return action;
    return nullptr;
}

QAction *pluginSwitch(MainWindow &window, const QString &name)
{
    for (auto menu : window.findChildren<QMenu *>())
        if (auto action = findAction(menu->actions(), name))
            return action;
    return nullptr;
}

QAction *toolbarAction(MainWindow &window, const QString &name)
{
    auto toolbar = window.findChild<QToolBar *>("tools");
    return toolbar ? findAction(toolbar->actions(), name) : nullptr;
}

QImage snapshot(QAction *command)
{
    qApp->setProperty("probeFrame", {});
    command->trigger();
    return qApp->property("probeFrame").value<QImage>();
}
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
        REQUIRE_MEDIA_FIXTURES();
        QFETCH(QString, extension);
        for (bool animated : {false, true}) {
            const auto path = sample((animated ? "animated." : "still.") + extension);
            const auto file = FileStamp::read(path);
            auto loaded = readImage(file, {}, budget);
            const auto &first = loaded.image;
            QVERIFY2(first.full(), qPrintable(first.error));
            QCOMPARE(first.original, QSize(16, 16));
            QCOMPARE(first.animated(), animated);
            QCOMPARE(first.frameCount, animated ? 2 : 1);
            QVERIFY(first.pixels.pixelColor(8, 8).red() > 180);
            const auto small = readImage(file, {1, 1}, 100).image;
            QVERIFY(small.pixels.isNull());
            QVERIFY(small.error.contains(QStringLiteral("decoding limit")));
            if (!animated)
                continue;
            auto stream = std::move(loaded.sequence);
            QVERIFY(stream);
            const auto b = stream->next();
            QVERIFY2(!b.pixels.isNull(), qPrintable(b.error));
            QVERIFY(b.pixels.pixelColor(8, 8).blue() > 180);
            QVERIFY(first.pixels.pixelColor(8, 8).red() > 180);
            QVERIFY(first.delayMs >= 100 && first.delayMs <= 150);
            QVERIFY(stream->rewind());
            const auto loop = stream->next();
            QCOMPARE(loop.pixels, first.pixels);
            QCOMPARE(loop.delayMs, first.delayMs);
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
        REQUIRE_MEDIA_FIXTURES();
        QFETCH(QString, name);
        QFETCH(int, plays);
        const auto file = FileStamp::read(sample(name));
        auto loaded = readImage(file, {}, budget);
        const auto &first = loaded.image;
        QCOMPARE(first.repeats, plays - 1);
        Animation player;
        QSignalSpy frames(&player, &Animation::frameReady);
        QSignalSpy errors(&player, &Animation::failed);
        player.start(file, std::move(loaded));
        QTRY_VERIFY_WITH_TIMEOUT(!player.playing(), 3500);
        QCOMPARE(errors.size(), 0);
        QCOMPARE(frames.size(), plays * 2 - 1);
        QVERIFY(player.currentImage().pixelColor(8, 8).blue() > 180);
        player.toggle();
        QVERIFY(player.playing());
        QTRY_VERIFY(player.currentImage().pixelColor(8, 8).red() > 180);
        QTRY_VERIFY_WITH_TIMEOUT(!player.playing(), 3500);
        QCOMPARE(frames.size(), plays * 4 - 1);
        QCOMPARE(errors.size(), 0);
        player.stop();
        QVERIFY(player.currentImage().isNull());
    }

    void modeSwitch_data() { formats_data(); }
    void modeSwitch()
    {
        REQUIRE_MEDIA_FIXTURES();
        QFETCH(QString, extension);
        MainWindow window;
        window.show();
        auto toggle = pluginSwitch(window, "test.modes");
        auto play = window.findChild<QAction *>("animation.toggle");
        auto shortcut = window.findChild<QAction *>("media.toggle");
        auto canvas = window.findChild<Canvas *>();
        QVERIFY(toggle);
        QVERIFY(play && shortcut && canvas);
        QCOMPARE(shortcut->shortcut(), QKeySequence(Qt::Key_Space));
        toggle->setChecked(true);
        auto still = toolbarAction(window, "test.modes.still");
        auto motion = toolbarAction(window, "test.modes.motion");
        auto video = toolbarAction(window, "test.modes.video");
        QVERIFY(still && motion && video);
        window.open(sample("still." + extension));
        QTRY_VERIFY(window.media().isStillImage());
        QVERIFY(still->isVisible() && !motion->isVisible() && !video->isVisible());
        QVERIFY(!play->isVisible() && !shortcut->isEnabled());
        QVERIFY(!play->isEnabled());
        window.open(sample("animated." + extension));
        QTRY_VERIFY(window.media().isAnimation());
        QVERIFY(!window.media().isStillImage() && !window.media().isVideo());
        QVERIFY(!still->isVisible() && motion->isVisible() && !video->isVisible());
        QVERIFY(play->isVisible() && play->isEnabled() && shortcut->isEnabled());
        QVERIFY(window.media().playing);
        QTest::keyClick(canvas, Qt::Key_Space);
        QVERIFY(!window.media().playing && !still->isVisible() && motion->isVisible());
        canvas->zoom(1.4);
        const auto view = window.media().mediaToView;
        const auto first = snapshot(motion);
        QCOMPARE(first.size(), QSize(16, 16));
        QTest::qWait(180);
        QCOMPARE(snapshot(motion), first);
        play->trigger();
        QTRY_VERIFY_WITH_TIMEOUT(snapshot(motion) != first, 2500);
        QCOMPARE(window.media().mediaToView, view);
        window.open(sample("animated.gif"));
        QTRY_VERIFY(window.media().isAnimation());
        window.open(sample("still.webp"));
        QTRY_VERIFY(window.media().isStillImage());
        QTest::qWait(220);
        QVERIFY(!window.media().playing && !motion->isVisible() && still->isVisible());
        QCOMPARE(window.media().filePath, sample("still.webp"));
        toggle->setChecked(false);
    }

    void stillOnlyPlugin()
    {
        REQUIRE_MEDIA_FIXTURES();
        MainWindow window;
        window.show();
        auto toggle = pluginSwitch(window, "test.static");
        QVERIFY(toggle);
        toggle->setChecked(true);
        window.open(sample("still.gif"));
        QTRY_VERIFY(window.media().isStillImage());
        auto start = toolbarAction(window, "test.static.start");
        QVERIFY(start && start->isVisible());
        start->trigger();
        QCOMPARE(qApp->property("stillProbe").toString(), "started");
        window.open(sample("animated.gif"));
        QTRY_VERIFY(window.media().isAnimation());
        QVERIFY(!start->isVisible() && !start->isEnabled());
        start->setVisible(true);
        start->setEnabled(true);
        start->trigger();
        QCOMPARE(qApp->property("stillProbe").toString(), "cleared");
        auto play = window.findChild<QAction *>("animation.toggle");
        auto label = window.findChild<QLabel *>("format");
        QVERIFY(play && label);
        QCOMPARE(label->text(), QStringLiteral("GIF animation"));
        play->trigger();
        QVERIFY(!window.media().playing && window.media().isAnimation());
        QCOMPARE(qApp->property("stillProbe").toString(), "cleared");
        window.open(sample("still.webp"));
        QTRY_VERIFY(window.media().isStillImage());
        QVERIFY(start->isVisible() && start->isEnabled());
        QCOMPARE(label->text(), "WEBP");
        QCOMPARE(qApp->property("stillProbe").toString(), "ready");
        toggle->setChecked(false);
    }

    void changedDuringPlayback()
    {
        REQUIRE_MEDIA_FIXTURES();
        QTemporaryDir directory;
        const auto path = directory.filePath("changed.gif");
        QVERIFY(QFile::copy(sample("animated.gif"), path));
        const auto file = FileStamp::read(path);
        auto loaded = readImage(file, {}, budget);
        const auto &first = loaded.image;
        QVERIFY(first.animated());
        Animation player;
        QSignalSpy errors(&player, &Animation::failed);
        player.start(file, std::move(loaded));
        QSignalSpy frames(&player, &Animation::frameReady);
        QTRY_VERIFY(!frames.isEmpty());
        QVERIFY(QFile::remove(path));
        QTRY_COMPARE_WITH_TIMEOUT(errors.size(), 1, 2500);
        QVERIFY(!player.playing() && player.currentImage().isNull());
    }

    void videoSwitch()
    {
        REQUIRE_MEDIA_FIXTURES();
        MainWindow window;
        window.show();
        auto play = window.findChild<QAction *>("animation.toggle");
        auto shortcut = window.findChild<QAction *>("media.toggle");
        auto toggle = pluginSwitch(window, "test.modes");
        QVERIFY(play && shortcut && toggle);
        toggle->setChecked(true);
        auto capture = toolbarAction(window, "test.modes.video");
        QVERIFY(capture);
        window.open(sample("animated.gif"));
        QTRY_VERIFY(window.media().isAnimation());
        window.open(sample("clip.mp4"));
        QTRY_VERIFY_WITH_TIMEOUT(window.media().isVideo(), 8000);
        QVERIFY(!window.media().isAnimation() && !window.media().isStillImage());
        QVERIFY(shortcut->isEnabled() && !play->isVisible());
        const bool playing = window.media().playing;
        shortcut->trigger();
        QTRY_VERIFY(window.media().playing != playing);
        QVERIFY(capture->isVisible() && capture->isEnabled());
        const auto frame = snapshot(capture);
        QVERIFY(!frame.isNull());
        QCOMPARE(frame.size(), window.media().pixelSize);
        window.open(sample("animated.webp"));
        QTRY_VERIFY(window.media().isAnimation());
        QTest::qWait(300);
        QVERIFY(window.media().isAnimation() && window.media().playing);
        QVERIFY(shortcut->isEnabled() && play->isVisible());
        QVERIFY(!capture->isVisible() && !capture->isEnabled());
        toggle->setChecked(false);
    }

    void corruptAndRenamed()
    {
        REQUIRE_MEDIA_FIXTURES();
        QTemporaryDir tmp;
        const auto file = tmp.filePath(QStringLiteral("测试 动图.GIF"));
        QVERIFY(QFile::copy(sample("still.webp"), file));
        const auto decoded = readImage(FileStamp::read(file), {}, budget).image;
        QVERIFY(decoded.full() && !decoded.animated());
        for (const auto ext : {"avif", "webp", "gif"}) {
            QFile source(sample(QStringLiteral("animated.") + ext));
            QVERIFY(source.open(QIODevice::ReadOnly));
            QFile broken(tmp.filePath(QStringLiteral("broken.") + ext));
            QVERIFY(broken.open(QIODevice::WriteOnly));
            broken.write(source.read(20));
            broken.close();
            const auto result = readImage(FileStamp::read(broken.fileName()), {}, budget).image;
            QVERIFY(result.pixels.isNull() && !result.error.isEmpty());
        }
    }

    void prefetchHandoff_data() { formats_data(); }
    void prefetchHandoff()
    {
        REQUIRE_MEDIA_FIXTURES();
        QFETCH(QString, extension);
        ImageQueue queue;
        const auto file = FileStamp::read(sample("animated." + extension));
        const QSize target(200, 200);
        queue.prefetch({file.path}, target);
        QTRY_VERIFY(queue.idle());
        QVERIFY(queue.cacheBytes() > file.bytes);
        LoadedImage loaded;
        queue.open(file, target, [&](LoadedImage image) { loaded = std::move(image); });
        QVERIFY(loaded.sequence);
        QCOMPARE(queue.cacheBytes(), 0);
        QVERIFY(loaded.image.pixels.pixelColor(8, 8).red() > 180);
        QVERIFY(loaded.sequence->next().pixels.pixelColor(8, 8).blue() > 180);
        LoadedImage reopened;
        queue.open(file, target, [&](LoadedImage image) { reopened = std::move(image); });
        QTRY_VERIFY(queue.idle());
        QVERIFY(reopened.sequence);
        QCOMPARE(reopened.image.pixels, loaded.image.pixels);
    }

    void sessionTransitions()
    {
        REQUIRE_MEDIA_FIXTURES();
        MediaSession session;
        QSignalSpy ready(&session, &MediaSession::ready);
        QSignalSpy errors(&session, &MediaSession::failed);
        QSignalSpy frames(&session, &MediaSession::imageFrame);
        QSignalSpy changed(&session, &MediaSession::changed);
        const auto target = QSize(200, 200);
        session.open(sample("animated.avif"), target);
        session.open(sample("still.gif"), target);
        session.open(sample("animated.webp"), target);
        QVERIFY(!session.media().ready() && !session.media().playing);
        QTRY_VERIFY(session.media().isAnimation());
        QCOMPARE(ready.size(), 1);
        QCOMPARE(changed.size(), 3);
        const auto serial = session.media().serial;
        session.open(sample("missing.png"), target);
        QVERIFY(!session.media().ready() && !session.media().playing);
        QVERIFY(session.media().pixelSize.isEmpty());
        QVERIFY(session.media().serial > serial);
        QCOMPARE(errors.size(), 1);
        frames.clear();
        session.open(sample("still.avif"), target);
        QTRY_VERIFY(session.media().isStillImage());
        session.togglePlayback();
        QTest::qWait(250);
        QCOMPARE(frames.size(), 1);
        QVERIFY(!session.media().playing);
        session.open(session.media().filePath, target);
        QTRY_VERIFY(session.media().isStillImage());
        QCOMPARE(session.media().filePath, sample("still.avif"));
        session.clear();
        QVERIFY(!session.media().ready() && session.media().filePath.isEmpty());
    }

    void previewAndOriginal()
    {
        REQUIRE_MEDIA_FIXTURES();
        QTemporaryDir directory;
        const auto path = directory.filePath("large.jpg");
        const QSize size(3000, 2000);
        QImage source(size, QImage::Format_RGB32);
        source.fill(Qt::green);
        QVERIFY(source.save(path));
        MediaSession session;
        session.open(path, {300, 200});
        QTRY_VERIFY(session.media().isStillImage());
        QVERIFY(session.preview());
        QCOMPARE(session.media().pixelSize, size);
        bool stale = false;
        session.requestImage([&](const QImage &, const QString &) { stale = true; });
        session.open(sample("animated.gif"), {300, 200});
        QTRY_VERIFY(session.media().isAnimation());
        session.open(path, {300, 200});
        QTRY_VERIFY(session.media().isStillImage());
        QImage original;
        session.requestImage([&](const QImage &image, const QString &) { original = image; });
        QTRY_COMPARE(original.size(), size);
        QVERIFY(!stale);
        session.updateView({}, size, 1.0);
        QTRY_VERIFY(!session.preview());
        QVERIFY(QFile::remove(path));
        QString reason;
        session.requestImage([&](const QImage &image, const QString &error) {
            QVERIFY(image.isNull());
            reason = error;
        });
        QVERIFY(!reason.isEmpty());
    }

    void manifestValidation()
    {
        QJsonObject data{{"id", "test.ocr"}, {"name", "OCR"}, {"version", "0.1"}, {"hasSettings", true}};
        QString error;
        const auto valid = Plugins::Manifest::parse(data, "en", error);
        QVERIFY2(valid, qPrintable(error));
        QCOMPARE(valid->version, "0.1");
        QVERIFY(valid->hasSettings);
        for (const auto key : {"id", "name", "version", "hasSettings"}) {
            auto invalid = data;
            invalid[key] = "";
            QVERIFY(!Plugins::Manifest::parse(invalid, "en", error));
            QVERIFY(!error.isEmpty());
        }
    }

    void registrationValidation()
    {
        using Mode = Alcor::MediaMode;
        Alcor::PluginRegistry registry;
        QVERIFY(!Plugins::validateRegistration(registry).isEmpty());
        registry.modes = {Mode::StillImage};
        QVERIFY(Plugins::validateRegistration(registry).isEmpty());
        const auto copy = registry.command("copy", "Copy text", [] {});
        registry.contextMenu = {Alcor::MenuItem::submenu("tools", "Tools", {copy})};
        registry.addToToolbar(copy);
        QVERIFY(Plugins::validateRegistration(registry).isEmpty());
        auto invalid = registry;
        invalid.command("copy", "Duplicate", [] {});
        QVERIFY(!Plugins::validateRegistration(invalid).isEmpty());
        invalid = registry;
        invalid.command("video", "Video", [] {}, {}, {Mode::Video});
        QVERIFY(!Plugins::validateRegistration(invalid).isEmpty());
        invalid = registry;
        invalid.addToToolbar(copy);
        QVERIFY(!Plugins::validateRegistration(invalid).isEmpty());
        invalid = registry;
        invalid.contextMenu = {Alcor::CommandId{"missing"}};
        QVERIFY(!Plugins::validateRegistration(invalid).isEmpty());
    }

    void pluginToolbarRegistration()
    {
        MainWindow window;
        auto toggle = pluginSwitch(window, "test.modes");
        QVERIFY(toggle);
        toggle->setChecked(true);
        QVERIFY(toolbarAction(window, "test.modes.video"));
        toggle->setChecked(false);
        QVERIFY(!toolbarAction(window, "test.modes.video"));
        toggle->setChecked(true);
        auto tools = window.findChild<QToolBar *>("tools");
        QVERIFY(tools);
        int count = 0;
        for (auto action : tools->actions()) {
            if (action->objectName() == "test.modes.video")
                ++count;
        }
        QCOMPARE(count, 1);
    }

    void pluginRequests()
    {
        PluginManager plugins;
        plugins.discover({QCoreApplication::applicationDirPath() + "/extensions"}, false);
        auto toggle = findAction(plugins.switches(), "test.modes");
        QVERIFY(toggle && toggle->isChecked());
        QMenu menu;
        const auto moving = [&] { return findAction(plugins.contextCommands(menu), "test.modes.moving"); };
        PluginManager::ImageReply pending;
        plugins.setImageProvider([&](PluginManager::ImageReply reply) { pending = std::move(reply); });
        Alcor::Media media;
        QVERIFY(!moving());
        media.mode = Alcor::MediaMode::StillImage;
        plugins.update(Alcor::Event::Ready, media);
        QVERIFY(!moving());
        QVERIFY(!menu.findChild<QMenu *>("test.modes.tools"));
        media.mode = Alcor::MediaMode::Animation;
        plugins.update(Alcor::Event::Ready, media);
        auto action = moving();
        QVERIFY(action && action->isVisible());
        qApp->setProperty("probeFrame", {});
        action->trigger();
        QVERIFY(pending);
        media.mode.reset();
        ++media.serial;
        plugins.update(Alcor::Event::Changed, media);
        media.mode = Alcor::MediaMode::Video;
        plugins.update(Alcor::Event::Ready, media);
        QCOMPARE(moving(), action);
        auto tools = menu.findChild<QMenu *>("test.modes.tools");
        QVERIFY(tools);
        auto video = findAction(plugins.toolbarCommands(), "test.modes.video");
        QVERIFY(video && tools->actions().contains(video));
        QVERIFY(plugins.overrideContextMenu(std::nullopt, menu).isEmpty());
        const auto selection = plugins.overrideContextMenu(QPointF(5, 5), menu);
        QCOMPARE(selection.size(), 1);
        QImage frame(4, 4, QImage::Format_RGB32);
        frame.fill(Qt::blue);
        pending(frame, {});
        QVERIFY(!qApp->property("probeFrame").isValid());
        action->trigger();
        toggle->setChecked(false);
        QVERIFY(!moving());
        toggle->setChecked(true);
        auto old = std::exchange(pending, {});
        QVERIFY(!selection.first()->isVisible());
        selection.first()->trigger();
        QVERIFY(!pending);
        action = moving();
        QVERIFY(action);
        action->trigger();
        old(frame, {});
        QVERIFY(!qApp->property("probeFrame").isValid());
        QVERIFY(pending);
        pending(frame, {});
        QCOMPARE(qApp->property("probeFrame").value<QImage>(), frame);
    }

    void saveOriginal()
    {
        REQUIRE_MEDIA_FIXTURES();
        QTemporaryDir directory;
        const auto input = sample("animated.webp");
        const auto output = directory.filePath("副本.webp");
        MediaSession session;
        session.open(input, {40, 40});
        QTRY_VERIFY(session.media().isAnimation());
        const auto serial = session.media().serial;
        session.saveCopy(FileStamp::read(output));
        QVERIFY(session.saving());
        QTRY_VERIFY(!session.saving());
        QCOMPARE(session.media().serial, serial);
        QVERIFY(session.media().isAnimation());
        QFile original(input), copy(output);
        QVERIFY(original.open(QIODevice::ReadOnly));
        QVERIFY(copy.open(QIODevice::ReadOnly));
        QCOMPARE(copy.readAll(), original.readAll());
    }

    void switchCancelsSave()
    {
        REQUIRE_MEDIA_FIXTURES();
        QTemporaryDir directory;
        const auto output = directory.filePath("unused.webp");
        MediaSession session;
        session.open(sample("animated.webp"), {40, 40});
        QTRY_VERIFY(session.media().isAnimation());
        QSignalSpy notices(&session, &MediaSession::message);
        // Hold the copy in the queue until the new file has invalidated it.
        auto pool = QThreadPool::globalInstance();
        const auto limit = pool->maxThreadCount();
        QSemaphore started, resume;
        pool->setMaxThreadCount(1);
        pool->start([&] {
            started.release();
            resume.acquire();
        });
        const auto running = started.tryAcquire(1, 3000);
        session.saveCopy(FileStamp::read(output));
        const auto queued = session.saving();
        session.open(sample("still.webp"), {40, 40});
        resume.release();
        pool->setMaxThreadCount(limit);
        pool->waitForDone();
        QVERIFY(running && queued);
        QTRY_VERIFY(session.media().isStillImage());
        QVERIFY(!session.saving());
        QVERIFY(!QFileInfo::exists(output));
        QVERIFY(notices.isEmpty());
    }

    void copyProtectsDestination()
    {
        QTemporaryDir directory;
        QFile input(directory.filePath("source")), output(directory.filePath("target"));
        QVERIFY(input.open(QIODevice::WriteOnly));
        QVERIFY(input.write(QByteArray(3 * 1024 * 1024, 'a')) > 0);
        input.close();
        QVERIFY(output.open(QIODevice::WriteOnly));
        output.write("keep");
        output.close();
        const auto source = FileStamp::read(input.fileName());
        const auto target = FileStamp::read(output.fileName());
        int checks = 0;
        QVERIFY(!Files::saveCopy(source, target, [&] { return ++checks < 3; }).isEmpty());
        QVERIFY(output.open(QIODevice::ReadOnly));
        QCOMPARE(output.readAll(), QByteArray("keep"));
        output.close();
        QVERIFY(output.open(QIODevice::WriteOnly));
        output.write("new data");
        output.close();
        QVERIFY(!Files::saveCopy(source, target, [] { return true; }).isEmpty());
        QVERIFY(output.open(QIODevice::ReadOnly));
        QCOMPARE(output.readAll(), QByteArray("new data"));
        QVERIFY(!Files::saveCopy(source, source, [] { return true; }).isEmpty());
    }

    void directoryNavigation()
    {
        QTemporaryDir directory;
        for (const auto name : {"2.GIF", "3.WEBP", "10.AVIF", "11.mp4", "x.txt"}) {
            QFile file(directory.filePath(name));
            QVERIFY(file.open(QIODevice::WriteOnly));
        }
        DirectoryIndex index;
        index.scan(directory.filePath("10.AVIF"));
        index.scan(directory.filePath("3.WEBP"));
        QTRY_VERIFY(!index.busy());
        QCOMPARE(index.count(), 4);
        QCOMPARE(index.position(), 1);
        QCOMPARE(index.step(1), directory.filePath("10.AVIF"));
        QCOMPARE(index.neighbours(), QStringList{directory.filePath("3.WEBP")});
        QSignalSpy selected(&index, &DirectoryIndex::afterRemoval);
        index.removed(directory.filePath("10.AVIF"));
        QCOMPARE(selected.size(), 1);
        QCOMPARE(selected.first().first().toString(), directory.filePath("11.mp4"));
        QVERIFY(!index.canStep(1));
    }

    void localSamples()
    {
        QDir media(ALCOR_LOCAL_MEDIA);
        if (!media.exists("100million_token.avif") || !media.exists("angry_fish.gif") ||
            !media.exists("tech_stack_tower.webp"))
            QSKIP("Optional local samples are not installed");
        MainWindow window;
        window.show();
        window.open(media.absoluteFilePath("100million_token.avif"));
        QTRY_VERIFY(window.media().isStillImage());
        QCOMPARE(window.media().pixelSize, QSize(480, 270));
        const auto fish = media.absoluteFilePath("angry_fish.gif");
        window.open(fish);
        QTRY_VERIFY(window.media().isAnimation());
        QCOMPARE(window.media().pixelSize, QSize(300, 300));
        const auto stamp = FileStamp::read(fish);
        auto loaded = readImage(stamp, {}, budget);
        auto reader = std::move(loaded.sequence);
        QVERIFY(reader && reader->rewind());
        QImage last;
        int changes = 0;
        for (int i = 0; i < 101; ++i) {
            auto frame = reader->next();
            QCOMPARE(frame.frameCount, 101);
            QVERIFY(!frame.pixels.isNull());
            if (!last.isNull() && frame.pixels != last)
                ++changes;
            last = frame.pixels;
        }
        QVERIFY(changes > 1);
        window.open(media.absoluteFilePath("tech_stack_tower.webp"));
        QTRY_VERIFY(window.media().isStillImage());
        QCOMPARE(window.media().pixelSize, QSize(1105, 1761));
    }

private:
    QTemporaryDir settings;
};

QTEST_MAIN(MediaTests)
#include "media_tests.moc"
