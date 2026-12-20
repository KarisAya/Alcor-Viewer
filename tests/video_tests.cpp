#include "ui/mainwindow.h"
#include "canvas/canvas.h"
#include "media/playback.h"
#include <QAudioOutput>
#include <QClipboard>
#include <QContextMenuEvent>
#include <QImageReader>
#include <QLabel>
#include <QMediaPlayer>
#include <QMenu>
#include <QSettings>
#include <QSlider>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QToolBar>
#include <QToolButton>
#include <QWindow>

class VideoTests final : public QObject {
    Q_OBJECT
    QTemporaryDir m_settings;

private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName("AlcorViewerTests");
        QCoreApplication::setApplicationName("VideoTests");
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settings.path());
    }

    void playback_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<bool>("audio");
        QTest::newRow("avc-aac") << QStringLiteral("电影 2.mp4") << true;
        QTest::newRow("vp9-opus") << QStringLiteral("电影 10.webm") << true;
        QTest::newRow("no-audio") << QStringLiteral("silent.mp4") << false;
    }

    void playback()
    {
        QFETCH(QString, name);
        QFETCH(bool, audio);
        const auto directory = qEnvironmentVariable("ALCOR_TEST_MEDIA");
        const auto path = directory + '/' + name;
        QVERIFY2(QFileInfo::exists(path), qPrintable(path));
        MainWindow window;
        window.resize(780, 500);
        window.show();
        auto playback = window.findChild<Playback *>();
        auto canvas = window.findChild<Canvas *>();
        auto volume = window.findChild<QSlider *>("volume");
        auto seek = window.findChild<QSlider *>("seek");
        auto mute = window.findChild<QToolButton *>("mute");
        QVERIFY(playback && canvas && volume && seek && mute);
        volume->setValue(0);
        window.open(path);
        QTRY_VERIFY_WITH_TIMEOUT(window.media().ready || !playback->player(), 12000);
        QVERIFY2(window.media().ready, qPrintable(window.findChild<QLabel *>("hint")->text()));
        auto player = playback->player();
        QVERIFY(player);
        QTRY_VERIFY(window.media().playing);
        QTRY_VERIFY(player->position() > 30);
        QTRY_VERIFY(seek->isEnabled());
        QCOMPARE(volume->isEnabled(), audio);
        QCOMPARE(mute->isEnabled(), audio);
        QCOMPARE(player->hasAudio(), audio);
        const auto initial = canvas->size();
        QCOMPARE(canvas->view().mode(), Viewport::Mode::Original);
        QCOMPARE(canvas->view().ratio(), 1.0);
        QCOMPARE(canvas->view().rect().center(), canvas->view().center());
        QTest::mouseMove(window.windowHandle(), {125, 155});
        QTRY_VERIFY_WITH_TIMEOUT(playback->isVisible(), 400);
        QCOMPARE(canvas->size(), initial);
        QVERIFY(canvas->rect().contains(playback->geometry()));
        QCOMPARE(playback->parentWidget(), canvas);
        auto toggle = window.findChild<QToolButton *>("toggleFit");
        QVERIFY(toggle && toggle->isEnabled());
        QTest::mouseClick(toggle, Qt::LeftButton);
        QCOMPARE(canvas->view().mode(), Viewport::Mode::Fit);
        const auto ratio = std::min(double(canvas->width()) / window.media().pixelSize.width(),
                                    double(canvas->height()) / window.media().pixelSize.height()) * canvas->devicePixelRatioF();
        QCOMPARE(canvas->view().ratio(), ratio);
        QTest::mouseClick(toggle, Qt::LeftButton);
        QCOMPARE(canvas->view().mode(), Viewport::Mode::Original);
        QTest::mouseDClick(canvas, Qt::LeftButton, {}, canvas->rect().center());
        QTest::mouseRelease(canvas, Qt::LeftButton, {}, canvas->rect().center());
        QCOMPARE(canvas->view().mode(), Viewport::Mode::Fit);
        QTest::keyClick(&window, Qt::Key_Space);
        QTRY_VERIFY(!window.media().playing);
        QCOMPARE(canvas->view().mode(), Viewport::Mode::Fit);
        QTest::mouseMove(window.windowHandle(), {100, 105});
        QTRY_VERIFY_WITH_TIMEOUT(playback->isVisible(), 400);
        QTest::mouseMove(window.windowHandle(), mute->mapTo(&window, mute->rect().center()));
        QTRY_COMPARE_WITH_TIMEOUT(volume->isVisible(), audio, 400);
        if (audio) {
            volume->setValue(36);
            mute->click();
            QCOMPARE(volume->value(), 0);
            QVERIFY(player->audioOutput()->isMuted());
            mute->click();
            QCOMPARE(volume->value(), 36);
            QVERIFY(!player->audioOutput()->isMuted());
        }
        const auto screens = qEnvironmentVariable("ALCOR_TEST_SCREENSHOTS");
        if (!screens.isEmpty())
            QVERIFY(window.grab().save(screens + "/floating-" + name + ".png"));
        QTest::mouseMove(window.windowHandle(), {300, 14});
        QTRY_VERIFY_WITH_TIMEOUT(!playback->isVisible() && !volume->isVisible(), 400);
        QCOMPARE(canvas->size(), initial);
        QTest::mouseMove(window.windowHandle(), {165, 145});
        QTRY_VERIFY_WITH_TIMEOUT(playback->isVisible(), 400);
        QTest::keyClick(&window, Qt::Key_F11);
        QTRY_VERIFY(window.isFullScreen());
        QTRY_COMPARE_WITH_TIMEOUT(canvas->size(), window.size(), 1500);
        QCOMPARE(playback->player(), player);
        QTest::keyClick(&window, Qt::Key_Escape);
        QTRY_VERIFY(!window.isFullScreen());
        QTRY_COMPARE_WITH_TIMEOUT(canvas->size(), initial, 1500);
        QCOMPARE(canvas->view().mode(), Viewport::Mode::Fit);
        QTest::mouseMove(window.windowHandle(), {188, 152});
        canvas->original();
        canvas->zoom(2.2);
        const auto afterZoom = canvas->view().rect();
        const auto center = canvas->rect().center();
        QTest::mousePress(canvas, Qt::LeftButton, {}, center);
        QTest::mouseMove(canvas, center + QPoint(45, 18));
        QTest::mouseRelease(canvas, Qt::LeftButton, {}, center + QPoint(45, 18));
        QVERIFY(canvas->view().rect() != afterZoom);
        const auto moved = canvas->view().rect();
        QTest::mousePress(seek, Qt::LeftButton, {}, seek->rect().center());
        QEvent leave(QEvent::Leave);
        QApplication::sendEvent(canvas, &leave);
        QVERIFY(playback->isVisible());
        QTest::mouseRelease(seek, Qt::LeftButton, {}, seek->rect().center());
        QVERIFY(!playback->isVisible());
        QTest::mouseMove(window.windowHandle(), {160, 181});
        QTRY_VERIFY(qAbs(player->position() - player->duration() / 2) < 220);
        QCOMPARE(canvas->view().rect(), moved);
        QVERIFY(!playback->playing());
        if (!screens.isEmpty())
            QVERIFY(window.grab().save(screens + "/video-" + name + ".png"));
        if (audio)
            mute->click();
        playback->toggle();
        QTRY_VERIFY(window.media().playing);
        QCOMPARE(canvas->view().mode(), Viewport::Mode::Manual);
        QCOMPARE(canvas->view().rect(), moved);
        const auto quarter = QPoint(seek->width() / 4, seek->height() / 2);
        QTest::mousePress(seek, Qt::LeftButton, {}, quarter);
        QTest::mouseRelease(seek, Qt::LeftButton, {}, quarter);
        QTRY_VERIFY(player->isPlaying());
        QTRY_VERIFY(qAbs(player->position() - player->duration() / 4) < 350);
        player->setPosition(player->duration() - 150);
        QTRY_COMPARE_WITH_TIMEOUT(player->mediaStatus(), QMediaPlayer::EndOfMedia, 5000);
        playback->toggle();
        QTRY_VERIFY(player->isPlaying() && player->position() < player->duration() / 2);
        window.open(directory + QStringLiteral("/照片 1.jpg"));
        QVERIFY(!playback->player());
        QTRY_VERIFY(window.media().isImage());
        QCOMPARE(window.media().pixelSize, QSize(1920, 1080));
        window.open(path);
        QTRY_VERIFY(window.media().ready);
        QCOMPARE(volume->value(), 0);
        if (audio) {
            playback->toggle();
            mute->click();
            QCOMPARE(volume->value(), 36);
        }
        window.open(directory + QStringLiteral("/照片 1.jpg"));
        QTRY_VERIFY(window.media().isImage());
    }

    void fitSmallVideo()
    {
        const auto path = qEnvironmentVariable("ALCOR_TEST_MEDIA") + "/silent.mp4";
        MainWindow window;
        window.resize(2304, 1440);
        window.show();
        window.open(path);
        auto canvas = window.findChild<Canvas *>();
        QTRY_VERIFY_WITH_TIMEOUT(window.media().ready && window.media().playing, 12000);
        QCOMPARE(canvas->view().ratio(), 1.0);
        QTest::keyClick(&window, Qt::Key_0, Qt::ControlModifier);
        QVERIFY(canvas->view().ratio() > 1.0);
        QCOMPARE(canvas->view().rect().width(), double(canvas->width()));
        auto playback = window.findChild<Playback *>();
        QTRY_VERIFY(playback->player()->position() > 150);
        QCOMPARE(canvas->view().mode(), Viewport::Mode::Fit);
        QTest::keyClick(&window, Qt::Key_1, Qt::ControlModifier);
        QCOMPARE(canvas->view().ratio(), 1.0);
    }

#ifdef SCREENSHOT_PLUGIN
    void screenshot_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<QSize>("size");
        QTest::newRow("avc-aac") << QStringLiteral("电影 2.mp4") << QSize(1920, 1080);
        QTest::newRow("vp9-opus") << QStringLiteral("电影 10.webm") << QSize(1280, 720);
        QTest::newRow("no-audio") << QStringLiteral("silent.mp4") << QSize(1920, 1080);
    }

    void screenshot()
    {
        if (QGuiApplication::platformName() != "offscreen")
            QSKIP("Use the offscreen clipboard");
        QFETCH(QString, name);
        QFETCH(QSize, size);
        const auto directory = qEnvironmentVariable("ALCOR_TEST_MEDIA");
        const auto screens = qEnvironmentVariable("ALCOR_TEST_SCREENSHOTS");
        QVideoFrame current;
        MainWindow window;
        window.resize(780, 500);
        window.show();
        auto toolbar = window.findChild<QToolBar *>("tools");
        auto extensions = window.findChild<QToolButton *>("extensions");
        auto canvas = window.findChild<Canvas *>();
        auto playback = window.findChild<Playback *>();
        auto notice = window.findChild<QLabel *>("notice");
        QVERIFY(toolbar && extensions && canvas && playback && notice);
        QAction *enable = nullptr;
        for (auto action : extensions->menu()->actions())
            if (action->objectName() == "org.alcorviewer.screenshot")
                enable = action;
        QVERIFY(enable && !enable->isChecked());
        enable->trigger();
        QAction *command = nullptr;
        for (auto action : toolbar->actions())
            if (action->objectName() == "org.alcorviewer.screenshot.copy")
                command = action;
        QVERIFY(command && !command->isVisible());
        auto button = qobject_cast<QToolButton *>(toolbar->widgetForAction(command));
        QVERIFY(button && !button->icon().isNull());
        QCOMPARE(button->toolButtonStyle(), Qt::ToolButtonIconOnly);
        connect(playback, &Playback::frameReady, &window, [&](const QVideoFrame &frame) { current = frame; });
        window.findChild<QSlider *>("volume")->setValue(0);
        window.open(directory + '/' + name);
        QTRY_VERIFY_WITH_TIMEOUT(window.media().isVideo() && window.media().playing && button->isVisible(), 12000);
        canvas->fit();
        auto clipboard = QApplication::clipboard();
        clipboard->setText("before capture");
        QTest::mouseClick(button, Qt::LeftButton);
        QVERIFY(window.media().playing);
        const auto playing = clipboard->image();
        QCOMPARE(playing.size(), size);
        QCOMPARE(playing, current.toImage());
        QVERIFY(notice->isVisible());
        QCOMPARE(notice->text(), QStringLiteral("截图已复制到剪贴板"));

        playback->toggle();
        QTRY_VERIFY(!window.media().playing);
        playback->player()->setPosition(3000);
        QTRY_VERIFY(qAbs(current.startTime() - 3000000) < 200000);
        canvas->zoom(4.0);
        const auto view = canvas->view().rect();
        const auto expected = current.toImage();
        QVERIFY(expected != playing);
        const auto center = canvas->rect().center();
        playback->pointerMoved(center);
        QVERIFY(playback->isVisible());
        notice->hide();
        QTimer::singleShot(10, &window, [&] {
            auto menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
            if (!menu)
                return;
            const auto actions = menu->actions();
            if (!screens.isEmpty())
                menu->grab().save(screens + "/screenshot-menu-" + name + ".png");
            if (actions == QList<QAction *>{command})
                QTest::mouseClick(menu, Qt::LeftButton, {}, menu->actionGeometry(command).center());
            menu->close();
            QCOMPARE(actions.size(), 1);
            QCOMPARE(actions.first(), command);
        });
        QContextMenuEvent event(QContextMenuEvent::Mouse, center, canvas->mapToGlobal(center));
        QApplication::sendEvent(canvas, &event);
        QCOMPARE(clipboard->image(), expected);
        QVERIFY(notice->isVisible() && !window.media().playing);
        QCOMPARE(canvas->view().rect(), view);
        if (!screens.isEmpty())
            QVERIFY(window.grab().save(screens + "/screenshot-" + name + ".png"));

        window.open(directory + QStringLiteral("/照片 1.jpg"));
        QTRY_VERIFY(window.media().isImage());
        QVERIFY(!button->isVisible() && !command->isVisible() && !command->isEnabled());
        QVERIFY(canvas->videoFrameImage().isNull());
        command->trigger();
        QCOMPARE(clipboard->image(), expected);
        QVERIFY(!notice->isVisible());
        enable->trigger();
    }
#endif

    void webp()
    {
        if (!QImageReader::supportedImageFormats().contains("webp"))
            QSKIP("Qt Image Formats WebP plugin unavailable");
        const auto path = qEnvironmentVariable("ALCOR_TEST_MEDIA") + QStringLiteral("/照片 3.webp");
        const auto decoded = ImageQueue::decode(FileStamp::read(path), {}, 32 * ImageQueue::MiB);
        QVERIFY2(decoded.full(), qPrintable(decoded.error));
        QCOMPARE(decoded.original, QSize(1920, 1080));
    }
};

QTEST_MAIN(VideoTests)
#include "video_tests.moc"
