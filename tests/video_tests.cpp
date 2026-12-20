#include "ui/mainwindow.h"
#include "canvas/canvas.h"
#include "media/playback.h"
#include <QAudioOutput>
#include <QImageReader>
#include <QLabel>
#include <QMediaPlayer>
#include <QSlider>
#include <QStandardPaths>
#include <QTest>
#include <QToolButton>
#include <QWindow>

class VideoTests final : public QObject {
    Q_OBJECT
private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName("AlcorViewerTests");
        QCoreApplication::setApplicationName("VideoTests");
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
