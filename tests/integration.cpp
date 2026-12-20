#include "canvas/canvas.h"
#include "core/media.h"
#include "media/imagequeue.h"
#include "media/playback.h"
#include "platform/files.h"
#include "plugins/pluginmanager.h"
#include "ui/mainwindow.h"

#include <QBuffer>
#include <QClipboard>
#include <QDir>
#include <QFile>
#include <QImageWriter>
#include <QLabel>
#include <QMediaPlayer>
#include <QMenu>
#include <QMimeData>
#include <QPluginLoader>
#include <QSettings>
#include <QSignalSpy>
#include <QSlider>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTest>
#include <QToolButton>
#include <QToolBar>
#include <QWindow>

namespace {
bool writeFile(const QString &path, const QByteArray &data)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(data) == data.size();
}

QByteArray bytes(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}

QImage image(QSize size = {320, 180})
{
    QImage result(size, QImage::Format_ARGB32);
    result.fill(QColor(17, 94, 182, 100));
    QPainter p(&result);
    p.fillRect(QRect(0, 0, size.width() / 2, size.height() / 2), QColor(255, 205, 90));
    return result;
}

void capture(QWidget &window, const QString &name)
{
    const auto directory = qEnvironmentVariable("ALCOR_TEST_SCREENSHOTS");
    if (!directory.isEmpty())
        QVERIFY(window.grab().save(directory + '/' + name + ".png"));
}

QAction *findAction(const QList<QAction *> &actions, const QString &id)
{
    for (auto action : actions)
        if (action->objectName() == id)
            return action;
    return nullptr;
}
}

class Integration final : public QObject {
    Q_OBJECT
private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName("AlcorViewerTests");
        QCoreApplication::setApplicationName("ViewerTests");
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settings.path());
    }

    void mixedDirectory()
    {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const auto dir = temp.path() + QStringLiteral("/相机 甲");
        QVERIFY(QDir().mkpath(dir + "/child"));
        for (const auto &name : {"1.jpg", "2.PNG", "10.mp4", "12.bmp", "13.png", "99.txt", "child/5.jpg"})
            QVERIFY(writeFile(dir + '/' + name, "dummy"));
        DirectoryIndex index;
        index.scan(dir + "/2.PNG");
        QVERIFY(!index.canStep(1));
        QTRY_VERIFY(!index.busy());
        QCOMPARE(index.count(), 5);
        QCOMPARE(index.position(), 1);
        QCOMPARE(index.step(-1), dir + "/1.jpg");
        QVERIFY(index.step(-1).isEmpty());
        QCOMPARE(index.step(1), dir + "/2.PNG");
        QCOMPARE(index.step(1), dir + "/10.mp4");
        QCOMPARE(index.neighbours(), QStringList({dir + "/12.bmp", dir + "/13.png"}));
        QCOMPARE(index.step(1), dir + "/12.bmp");
        QCOMPARE(index.step(1), dir + "/13.png");
        QVERIFY(!index.canStep(1));
        index.scan(dir + "/1.jpg");
        index.scan(dir + "/child/5.jpg");
        QTRY_VERIFY(!index.busy());
        QCOMPARE(index.count(), 1);
        QCOMPARE(index.position(), 0);
        index.scan(dir + "/missing/5.jpg");
        QTRY_VERIFY(!index.busy());
        QVERIFY(!index.error().isEmpty());
        QVERIFY(!index.canStep(1));
    }

    void removalOrdering()
    {
        QTemporaryDir temp;
        const auto a = temp.filePath("a1.png"), b = temp.filePath("a2.png"), c = temp.filePath("a10.png");
        for (const auto &path : {a, b, c})
            QVERIFY(writeFile(path, "abc"));
        DirectoryIndex index;
        QSignalSpy selected(&index, &DirectoryIndex::afterRemoval);
        index.scan(b);
        index.removed(b);
        QTRY_COMPARE(selected.count(), 1);
        QCOMPARE(selected.takeFirst().first().toString(), c);
        index.removed(c);
        QCOMPARE(selected.takeFirst().first().toString(), a);
        index.removed(a);
        QVERIFY(selected.takeFirst().first().toString().isEmpty());
        QCOMPARE(index.count(), 0);
    }

    void atomicCopy()
    {
        QTemporaryDir temp;
        const auto path = temp.filePath(QStringLiteral("图片 甲.png"));
        QVERIFY(image().save(path));
        const auto source = FileStamp::read(path);
        const auto target = temp.filePath("target.png");
        QVERIFY(writeFile(target, "existing"));
        const auto old = FileStamp::read(target);
        auto yes = [] { return true; };
        QVERIFY(!Files::saveCopy(source, source, yes).isEmpty());
        int count = 0;
        QVERIFY(!Files::saveCopy(source, old, [&] { return ++count == 1; }).isEmpty());
        QCOMPARE(bytes(target), "existing");
        QVERIFY(Files::saveCopy(source, old, yes).isEmpty());
        QCOMPARE(bytes(target), bytes(path));
        const auto copy = temp.filePath("new.png");
        QVERIFY(Files::saveCopy(source, FileStamp::read(copy), yes).isEmpty());
        QCOMPARE(bytes(copy), bytes(path));
        QVERIFY(writeFile(path, "replacement"));
        QVERIFY(!source.current());
        QVERIFY(!Files::saveCopy(source, FileStamp::read(target), yes).isEmpty());
        QCOMPARE(bytes(target), bytes(copy));
        QVERIFY(!Files::trash(source).isEmpty());
        QCOMPARE(bytes(path), "replacement");
    }

    void orientationAndBudgets()
    {
        QTemporaryDir temp;
        const auto jpg = temp.filePath("rotated.jpg");
        // A TIFF IFD0 in an APP1 segment with EXIF Orientation=6 (90 degrees CW).
        QByteArray data;
        QBuffer buffer(&data);
        QVERIFY(buffer.open(QIODevice::WriteOnly));
        QVERIFY(image({1200, 600}).save(&buffer, "JPEG"));
        data.insert(2, QByteArray::fromHex("ffe1002245786966000049492a0008000000010012010300010000000600000000000000"));
        QVERIFY(writeFile(jpg, data));
        const auto stamp = FileStamp::read(jpg);
        const auto full = ImageQueue::decode(stamp, {}, 8 * ImageQueue::MiB);
        QVERIFY2(full.full(), qPrintable(full.error));
        QCOMPARE(full.original, QSize(600, 1200));
        QVERIFY(full.pixels.pixelColor(500, 100).red() > 220);
        const auto preview = ImageQueue::decode(stamp, {150, 300}, ImageQueue::MiB);
        QVERIFY2(preview.limited, qPrintable(preview.error));
        QCOMPARE(preview.pixels.size(), QSize(150, 300));
        QVERIFY(!ImageQueue::decode(stamp, {}, ImageQueue::MiB).error.isEmpty());
        const auto png = temp.filePath("huge.png");
        QVERIFY(image({800, 600}).save(png));
        QVERIFY(!ImageQueue::decode(FileStamp::read(png), {100, 100}, 32 * 1024).error.isEmpty());
        const auto bmp = temp.filePath("test.bmp");
        QVERIFY(image().save(bmp));
        QVERIFY(ImageQueue::decode(FileStamp::read(bmp), {}, ImageQueue::MiB).full());
    }

    void queueDropsOldReplies()
    {
        QTemporaryDir temp;
        const auto path = temp.filePath("test.png");
        QVERIFY(image().save(path));
        auto stamp = FileStamp::read(path);
        ImageQueue queue;
        int old = 0, current = 0;
        queue.request(stamp, {}, [&](const auto &) { ++old; });
        queue.reset();
        queue.request(stamp, {}, [&](const Decoded &value) { QVERIFY(value.full()); ++current; });
        queue.request(stamp, {}, [&](const Decoded &value) { QVERIFY(value.full()); ++current; });
        QTRY_VERIFY(queue.idle());
        QCOMPARE(old, 0);
        QCOMPARE(current, 2);
        QVERIFY(queue.cacheBytes() > 0);
        queue.request(stamp, {1, 1}, [&](const Decoded &value) { QVERIFY(value.full()); ++current; });
        QCOMPARE(current, 3);
        QVERIFY(image({80, 40}).save(path));
        stamp = FileStamp::read(path);
        queue.request(stamp, {}, [&](const Decoded &value) { QCOMPARE(value.original, QSize(80, 40)); ++current; });
        QTRY_COMPARE(current, 4);
        queue.forget(path);
        QCOMPARE(queue.cacheBytes(), 0);
    }

    void mediaChrome()
    {
        QTemporaryDir temp;
        const auto first = temp.filePath("01.png");
        const auto last = temp.filePath("02.jpg");
        QVERIFY(image().save(first));
        QVERIFY(image({3200, 1800}).save(last));
        MainWindow window;
        window.resize(1000, 650);
        window.show();
        window.open(first);
        auto back = window.findChild<QToolButton *>("previous");
        auto next = window.findChild<QToolButton *>("next");
        auto fit = window.findChild<QToolButton *>("toggleFit");
        auto fullscreen = window.findChild<QToolButton *>("fullscreen");
        auto zoom = window.findChild<QSlider *>("zoom");
        auto canvas = window.findChild<Canvas *>();
        QVERIFY(back && next && fit && canvas && zoom && fullscreen);
        // Use window-local coordinates even when a scaled window exceeds the virtual screen.
        auto moveOverCanvas = [&](QPoint point) {
            QTest::mouseMove(window.windowHandle(), canvas->mapTo(&window, point));
        };
        QTRY_VERIFY(window.media().isImage() && next->isEnabled());
        QVERIFY(!window.findChild<QPushButton *>("choose")->isVisible());
        QCOMPARE(window.findChild<QLabel *>("format")->text(), "PNG");
        QCOMPARE(window.findChild<QLabel *>("details")->text(), QStringLiteral("320 × 180"));
        QVERIFY(!window.findChild<QLabel *>("fileSize")->text().isEmpty());
        QCOMPARE(canvas->view().mode(), Viewport::Mode::Original);
        QCOMPARE(canvas->view().ratio(), 1.0);
        QCOMPARE(canvas->view().rect().center(), canvas->view().center());
        QCOMPARE(canvas->grab().toImage().pixelColor(1, 1), QColor(Qt::black));
        moveOverCanvas(canvas->rect().center());
        QVERIFY(!back->isVisible() && !next->isVisible());
        moveOverCanvas({2, canvas->height() / 2});
        QVERIFY(!back->isVisible() && !next->isVisible());
        QTest::mouseClick(fit, Qt::LeftButton);
        QCOMPARE(canvas->view().mode(), Viewport::Mode::Fit);
        QVERIFY(canvas->view().ratio() > 1.);
        QCOMPARE(canvas->view().rect().width(), double(canvas->width()));
        window.resize(950, 440);
        QTRY_COMPARE(canvas->view().rect().height(), double(canvas->height()));
        QTest::mouseClick(fit, Qt::LeftButton);
        QCOMPARE(canvas->view().mode(), Viewport::Mode::Original);
        QCOMPARE(canvas->view().ratio(), 1.0);
        QTest::mouseClick(zoom, Qt::LeftButton, {}, {zoom->width() * 3 / 4, zoom->height() / 2});
        QCOMPARE(canvas->view().mode(), Viewport::Mode::Manual);
        QVERIFY(canvas->view().ratio() > 1.);
        QTest::keyClick(&window, Qt::Key_0, Qt::ControlModifier);
        QCOMPARE(canvas->view().mode(), Viewport::Mode::Fit);
        moveOverCanvas({canvas->width() - 3, canvas->height() / 2});
        QTRY_VERIFY(next->isVisible() && !back->isVisible());
        capture(window, "edge");
        QTest::mouseClick(next, Qt::LeftButton);
        QTRY_VERIFY(window.media().isImage() && window.media().filePath == last);
        QVERIFY(!next->isVisible());
        QCOMPARE(canvas->view().ratio(), 1.0);
        QCOMPARE(window.findChild<QLabel *>("format")->text(), "JPG");
        QTRY_VERIFY(window.findChild<QLabel *>("preview")->text().isEmpty());
        moveOverCanvas({2, canvas->height() / 2});
        QTRY_VERIFY(back->isVisible() && !next->isVisible());
        moveOverCanvas(canvas->rect().center());
        QTRY_VERIFY(!back->isVisible());
        QTest::mouseClick(fit, Qt::LeftButton);
        QVERIFY(canvas->view().ratio() < 1.);
        QCOMPARE(canvas->view().rect().height(), double(canvas->height()));
        QTest::mouseClick(fullscreen, Qt::LeftButton);
        QTRY_VERIFY(window.isFullScreen());
        QTRY_COMPARE(canvas->size(), window.size());
        moveOverCanvas({canvas->width() / 2, canvas->height() - 1});
        QTRY_VERIFY(fullscreen->isVisible());
        QTest::mouseClick(fullscreen, Qt::LeftButton);
        QTRY_VERIFY(!window.isFullScreen());
        QTest::keyClick(&window, Qt::Key_1, Qt::ControlModifier);
        QCOMPARE(canvas->view().mode(), Viewport::Mode::Original);
        window.resize(460, 300);
        QTRY_VERIFY(fit->isVisible() && fullscreen->isVisible());
        for (auto id : {"details", "fileSize", "format"}) {
            auto label = window.findChild<QLabel *>(id);
            QTRY_VERIFY_WITH_TIMEOUT(label->width() >= label->fontMetrics().horizontalAdvance(label->text()), 500);
        }
        capture(window, "small");
    }

    void windowNavigationAndClipboard()
    {
        QTemporaryDir temp;
        const auto first = temp.filePath(QStringLiteral("相片 1.png"));
        const auto broken = temp.filePath(QStringLiteral("相片 2.png"));
        const auto last = temp.filePath(QStringLiteral("相片 10.bmp"));
        QVERIFY(image().save(first));
        QVERIFY(image({800, 600}).save(last));
        QVERIFY(writeFile(broken, "not valid"));
        MainWindow window;
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        capture(window, "empty");
        QVERIFY(window.findChild<QPushButton *>("choose")->isVisible());
        auto open = window.findChild<QAction *>("file.open");
        QVERIFY(open && open->shortcut() == QKeySequence(QKeySequence::Open));
        QVERIFY(!window.findChild<QToolBar *>("tools")->actions().contains(open));
        auto copy = window.findChild<QAction *>("image.copy");
        auto copyPath = window.findChild<QAction *>("file.copyPath");
        auto next = window.findChild<QAction *>("media.next");
        auto previous = window.findChild<QAction *>("media.previous");
        QVERIFY(copy && copyPath && next && previous);
        QVERIFY(!copy->isEnabled());
        QMimeData mime;
        mime.setUrls({QUrl::fromLocalFile(first)});
#if QT_VERSION >= QT_VERSION_CHECK(6, 12, 0)
        QDragEnterEvent drag(QPointF(20, 20), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
#else
        QDragEnterEvent drag(QPoint(20, 20), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
#endif
        QApplication::sendEvent(&window, &drag);
        QVERIFY(drag.isAccepted());
        QDropEvent drop({20, 20}, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(&window, &drop);
        QVERIFY(drop.isAccepted());
        QTRY_VERIFY(window.media().isImage() && next->isEnabled());
        QVERIFY(!previous->isEnabled());
        QCOMPARE(window.media().pixelSize, QSize(320, 180));
        capture(window, "image");
        if (QGuiApplication::platformName() == "offscreen") {
            copy->trigger();
            const auto clipboard = QApplication::clipboard()->image();
            QCOMPARE(clipboard.size(), QSize(320, 180));
            QCOMPARE(clipboard.pixelColor(300, 160).alpha(), 100);
            copyPath->trigger();
            QCOMPARE(QApplication::clipboard()->text(), QDir::toNativeSeparators(first));
        }
        QTest::keyClick(&window, Qt::Key_Right);
        QTRY_VERIFY(window.findChild<QLabel *>("heading")->text().contains(QStringLiteral("无法打开")));
        QCOMPARE(window.media().filePath, broken);
        QVERIFY(!copy->isEnabled());
        QVERIFY(previous->isEnabled() && next->isEnabled());
        capture(window, "error");
        next->trigger();
        QTRY_VERIFY(window.media().isImage());
        QCOMPARE(window.media().filePath, last);
        QVERIFY(!next->isEnabled());
        auto canvas = window.findChild<Canvas *>();
        QVERIFY(canvas);
        QCOMPARE(canvas->view().mode(), Viewport::Mode::Original);
        QTest::mouseDClick(canvas, Qt::LeftButton, {}, canvas->rect().center());
        QCOMPARE(canvas->view().mode(), Viewport::Mode::Fit);
        QTest::mouseDClick(canvas, Qt::LeftButton, {}, canvas->rect().center());
        QCOMPARE(canvas->view().mode(), Viewport::Mode::Original);
        QTest::keyClick(&window, Qt::Key_F11);
        QTRY_VERIFY(window.isFullScreen());
        QTest::keyClick(&window, Qt::Key_Escape);
        QTRY_VERIFY(!window.isFullScreen());
        QCOMPARE(canvas->view().mode(), Viewport::Mode::Original);
        window.open(broken);
        window.open(first);
        QTRY_VERIFY(window.media().isImage());
        QCOMPARE(window.media().filePath, first);
        QVERIFY(writeFile(first, "changed"));
        if (QGuiApplication::platformName() == "offscreen") {
            QApplication::clipboard()->setText("preserved");
            copy->trigger();
            QCOMPARE(QApplication::clipboard()->text(), "preserved");
        }
    }

#ifdef EXAMPLE_PLUGIN
    void pluginLifecycle()
    {
        const auto plugin = qEnvironmentVariable("ALCOR_TEST_PLUGIN", QStringLiteral(EXAMPLE_PLUGIN));
        QTemporaryDir temp;
        const auto filename = QFileInfo(plugin).fileName();
        QVERIFY(QFile::copy(plugin, temp.filePath("B" + filename)));
        QVERIFY(writeFile(temp.filePath("C" + filename), "invalid library"));
        PluginManager manager;
        manager.discover({QFileInfo(plugin).absolutePath(), temp.path()}, false);
        QCOMPARE(manager.problems().size(), 2);
        auto toggle = findAction(manager.switches(), "org.alcorviewer.example");
        auto action = findAction(manager.commands("toolbar.topLeft"), "org.alcorviewer.example.toggle");
        auto context = findAction(manager.commands("viewer.context"), "org.alcorviewer.example.toggle");
        QVERIFY(toggle && action);
        QCOMPARE(action, context);
        QVERIFY(!toggle->isChecked() && !action->isVisible());
        toggle->setChecked(true);
        toggle->setChecked(true);
        QVERIFY(!action->isVisible());
        Alcor::Media media;
        media.serial = 1;
        media.kind = Alcor::Kind::Image;
        media.ready = true;
        media.pixelSize = {800, 600};
        manager.update(Alcor::Event::Ready, media);
        QVERIFY(action->isEnabled() && action->isVisible());
        QSignalSpy message(&manager, &PluginManager::message);
        action->trigger();
        QCOMPARE(message.count(), 1);
        QVERIFY2(action->isChecked(), qPrintable(message.at(0).at(0).toString()));
        QVERIFY(message.at(0).at(0).toString().contains("800 × 600 px"));
        QVERIFY(!manager.press({20, 20}));
        QVERIFY(manager.press({400, 300}));
        manager.drag({200, 200});
        manager.release(false);
        QVERIFY(manager.cursor({200, 200}).has_value());
        QVERIFY(!manager.cursor({400, 300}).has_value());
        auto overlay = image(media.pixelSize);
        const auto before = overlay;
        QPainter painter(&overlay);
        manager.paint(painter);
        painter.end();
        QVERIFY(before != overlay);
        context->trigger();
        QVERIFY(!action->isChecked());
        QVERIFY(!manager.press({200, 200}));
        action->trigger();
        QVERIFY(manager.press({400, 300}));
        toggle->setChecked(false);
        QVERIFY(!manager.captured());
        QVERIFY(!action->isVisible());
        QVERIFY(!manager.press({400, 300}));
        toggle->setChecked(true);
        action->trigger();
        QCOMPARE(message.count(), 3);
        QVERIFY(manager.press({400, 300}));
        ++media.serial;
        media.kind = Alcor::Kind::Video;
        manager.update(Alcor::Event::Changed, media);
        QVERIFY(!manager.captured());
        QVERIFY(!action->isVisible());
        QVERIFY(!manager.press({400, 300}));
    }

    void actualPluginControls()
    {
        QTemporaryDir temp;
        const auto path = temp.filePath("large.png");
        QVERIFY(image({1800, 1200}).save(path));
        MainWindow window;
        window.resize(820, 530);
        window.show();
        window.open(path);
        QTRY_VERIFY(window.media().isImage());
        auto extensions = window.findChild<QToolButton *>("extensions");
        auto toolbar = window.findChild<QToolBar *>("tools");
        QVERIFY(extensions && toolbar);
        auto enable = findAction(extensions->menu()->actions(), "org.alcorviewer.example");
        auto command = findAction(toolbar->actions(), "org.alcorviewer.example.toggle");
        QVERIFY(enable && command);
        QVERIFY(!enable->isChecked());
        QVERIFY(!command->isVisible());
        enable->trigger();
        QVERIFY(command->isVisible());
        auto button = toolbar->widgetForAction(command);
        QVERIFY(button);
        QTRY_VERIFY(button->isVisible());
        QTest::mouseClick(button, Qt::LeftButton);
        QVERIFY(command->isChecked());
        auto canvas = window.findChild<Canvas *>();
        canvas->original();
        const auto center = canvas->rect().center();
        const auto start = canvas->view().rect();
        QTest::mousePress(canvas, Qt::LeftButton, {}, center);
        QTest::mouseMove(canvas, center + QPoint(120, 90));
        QTest::mouseRelease(canvas, Qt::LeftButton, {}, center + QPoint(120, 90));
        QCOMPARE(canvas->view().rect(), start);
        capture(window, "plugin");
        QTest::mousePress(canvas, Qt::MiddleButton, {}, center);
        QTest::mouseMove(canvas, center + QPoint(75, 20));
        QTest::mouseRelease(canvas, Qt::MiddleButton, {}, center + QPoint(75, 20));
        QVERIFY(canvas->view().rect() != start);
        QTimer::singleShot(10, &window, [&] {
            auto menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
            if (!menu)
                return;
            capture(*menu, "menu");
            auto actions = menu->actions();
            menu->close();
            QCOMPARE(actions.size(), 7);
            QCOMPARE(actions.at(0)->objectName(), "image.copy");
            QCOMPARE(actions.at(1)->objectName(), "file.trash");
            QCOMPARE(actions.at(2)->objectName(), "file.copyPath");
            QCOMPARE(actions.at(3)->objectName(), "file.saveAs");
            QCOMPARE(actions.at(4)->objectName(), "file.reveal");
            QVERIFY(actions.at(5)->isSeparator());
            QCOMPARE(actions.last(), command);
            actions.last()->trigger();
        });
        QContextMenuEvent event(QContextMenuEvent::Mouse, center, canvas->mapToGlobal(center));
        QApplication::sendEvent(canvas, &event);
        QVERIFY(!command->isChecked());
        enable->trigger();
        QVERIFY(!command->isVisible());
    }

    void pluginDisappearedBeforeLoad()
    {
        QTemporaryDir temp;
        const auto path = temp.filePath(QFileInfo(EXAMPLE_PLUGIN).fileName());
        QVERIFY(QFile::copy(EXAMPLE_PLUGIN, path));
        PluginManager manager;
        manager.discover({temp.path()}, false);
        QCOMPARE(manager.switches().size(), 1);
        auto toggle = manager.switches().first();
        toggle->setChecked(true);
        Alcor::Media media;
        media.kind = Alcor::Kind::Image;
        media.ready = true;
        manager.update(Alcor::Event::Ready, media);
        QVERIFY(QFile::remove(path));
        manager.commands("viewer.context").first()->trigger();
        QVERIFY(!toggle->isChecked() && !toggle->isEnabled());
        QVERIFY(!manager.problems().isEmpty());
    }
#endif

#ifdef SCREENSHOT_PLUGIN
    void screenshotPlugin()
    {
        if (QGuiApplication::platformName() != "offscreen")
            QSKIP("Use the offscreen clipboard");
        const auto plugin = qEnvironmentVariable("ALCOR_TEST_SCREENSHOT_PLUGIN", QStringLiteral(SCREENSHOT_PLUGIN));
        PluginManager manager;
        manager.discover({QFileInfo(plugin).absolutePath()}, false);
        auto enable = findAction(manager.switches(), "org.alcorviewer.screenshot");
        auto command = findAction(manager.commands("toolbar.topLeft"), "org.alcorviewer.screenshot.copy");
        QVERIFY(enable && command);
        QCOMPARE(command, findAction(manager.commands("viewer.context"), command->objectName()));
        QVERIFY(!command->icon().isNull() && command->isIconVisibleInMenu());
        QVERIFY(!enable->isChecked() && !command->isVisible());
        enable->setChecked(true);
        Alcor::Media media;
        media.kind = Alcor::Kind::Video;
        manager.update(Alcor::Event::Changed, media);
        QVERIFY(!command->isVisible());

        Canvas canvas(manager);
        const QVideoFrame frame(image({800, 600}));
        canvas.setVideo(frame, frame.size());
        canvas.zoom(3);
        media.ready = true;
        media.pixelSize = frame.size();
        manager.update(Alcor::Event::Ready, media);
        QVERIFY(command->isVisible() && command->isEnabled());
        PluginManager::ImageReply reply;
        manager.setImageProvider([&](auto callback) { reply = std::move(callback); });
        QSignalSpy messages(&manager, &PluginManager::message);
        auto clipboard = QApplication::clipboard();
        clipboard->setText("preserved");
        command->trigger();
        QVERIFY(reply);
        reply({}, "no frame");
        QCOMPARE(clipboard->text(), "preserved");
        QCOMPARE(messages.size(), 1);
        QVERIFY(messages.takeFirst().first().toString().contains("no frame"));

        command->trigger();
        auto previous = reply;
        enable->setChecked(false);
        QVERIFY(!command->isVisible() && !command->isEnabled());
        enable->setChecked(true);
        command->trigger();
        previous(canvas.videoFrameImage(), {});
        ++media.serial;
        media.kind = Alcor::Kind::Image;
        manager.update(Alcor::Event::Changed, media);
        reply(canvas.videoFrameImage(), {});
        reply = {};
        command->trigger();
        QVERIFY(!command->isVisible() && !command->isEnabled() && !reply);
        QCOMPARE(clipboard->text(), "preserved");
        QVERIFY(messages.isEmpty());

        ++media.serial;
        media.kind = Alcor::Kind::Video;
        manager.update(Alcor::Event::Ready, media);
        command->trigger();
        QVERIFY(reply);
        reply(canvas.videoFrameImage(), {});
        QCOMPARE(clipboard->image().size(), frame.size());
        QCOMPARE(clipboard->image(), frame.toImage());
        QCOMPARE(messages.size(), 1);
        canvas.setImage(image(), {320, 180});
        QVERIFY(canvas.videoFrameImage().isNull());
    }
#endif

private:
    QTemporaryDir m_settings;
};
QTEST_MAIN(Integration)
#include "integration.moc"
