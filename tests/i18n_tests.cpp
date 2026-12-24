#include "app/startup.h"
#include "canvas/canvas.h"
#include "ui/mainwindow.h"
#include "ui/viewbar.h"
#include <QClipboard>
#include <QJsonArray>
#include <QLabel>
#include <QLayout>
#include <QPushButton>
#include <QSlider>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QToolButton>
#include <QtConcurrentRun>
#include <QtTest>

class I18nTests final : public QObject {
    Q_OBJECT
private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName("AlcorTests");
        QCoreApplication::setApplicationName("AlcorI18nTest");
    }

    void languagePriority()
    {
        const auto system = [](const QStringList &languages) {
            return parseStartupOptions({"viewer"}, languages).language;
        };
        QCOMPARE(system({}), "en");
        QCOMPARE(system({"de", "fr"}), "en");
        QCOMPARE(system({"ja-JP", "zh-CN", "en-US"}), "ja");
        QCOMPARE(system({"en-GB", "zh-CN"}), "en");
        QCOMPARE(system({"zh"}), "zh_CN");
        QCOMPARE(system({"zh_SG"}), "zh_CN");
        QCOMPARE(system({"zh_CN.UTF-8"}), "zh_CN");
        QCOMPARE(system({"zh-Hans-HK"}), "zh_TW");
        QCOMPARE(system({"zh-TW", "zh-Hant", "zh", "en"}), "zh_TW");
        QCOMPARE(system({"zh-HK", "zh-Hans-SG"}), "zh_TW");
        QCOMPARE(system(QLocale("zh_TW").uiLanguages()), "zh_TW");
        QCOMPARE(system(QLocale("zh_CN").uiLanguages()), "zh_CN");
    }

    void commandLine()
    {
        const auto path = QStringLiteral("D:\\Photos\\测试 100%.jpg");
        const QStringList system{"zh-Hans-CN"};
        auto options = parseStartupOptions({"viewer", "--lang", "en", path}, system);
        QVERIFY(options.error.isEmpty());
        QCOMPARE(options.language, "en");
        QCOMPARE(options.file, path);
        options = parseStartupOptions({"viewer", "--lang=zh_CN", path}, {"en"});
        QCOMPARE(options.language, "zh_CN");
        QCOMPARE(options.file, path);
        options = parseStartupOptions({"viewer", "--lang", "zh-TW"}, system);
        QCOMPARE(options.language, "zh_TW");
        QVERIFY(options.file.isEmpty());
        QCOMPARE(parseStartupOptions({"viewer", "--lang", "fr-FR"}, system).language, "en");
        QCOMPARE(parseStartupOptions({"viewer", "--lang", "ja-JP", path}, system).language, "ja");
        options = parseStartupOptions({"viewer", path}, system);
        QCOMPARE(options.language, "zh_CN");
        QCOMPARE(options.file, path);
        QCOMPARE(parseStartupOptions({"viewer", "--", "--lang"}, system).file, "--lang");
        QVERIFY(!parseStartupOptions({"viewer", "--lang"}, system).error.isEmpty());
    }

    void missingCatalog()
    {
        const UiTranslations translations("missing");
        QCOMPARE(translations.language(), "en");
        QCOMPARE(MainWindow::tr("Open File"), "Open File");
    }

    void viewer_data()
    {
        QTest::addColumn<QString>("language");
        QTest::newRow("simplified") << QStringLiteral("zh_CN");
        QTest::newRow("english") << QStringLiteral("en");
    }

    void viewer()
    {
        QFETCH(QString, language);
        const bool zh = language == "zh_CN";
        const UiTranslations translations(language);
        QCOMPARE(translations.language(), language);
        MainWindow window(translations.language());
        const auto open = window.findChild<QPushButton *>("choose");
        const auto action = window.findChild<QAction *>("file.open");
        const auto plugins = window.findChild<QToolButton *>("extensions");
        const auto canvas = window.findChild<Canvas *>();
        const auto zoom = window.findChild<QSlider *>("zoom");
        const auto play = window.findChild<QToolButton *>("playPause");
        QVERIFY(open && action && plugins && canvas && zoom && play);
        QCOMPARE(open->text(), zh ? QStringLiteral("打开文件") : QStringLiteral("Open File"));
        QCOMPARE(action->text(), open->text());
        QVERIFY(action->toolTip().startsWith(open->text()));
        QCOMPARE(plugins->toolTip(), zh ? QStringLiteral("管理插件") : QStringLiteral("Manage plugins"));
        QCOMPARE(canvas->accessibleName(), zh ? QStringLiteral("媒体画布") : QStringLiteral("Media canvas"));
        QCOMPARE(zoom->accessibleName(), zh ? QStringLiteral("缩放比例") : QStringLiteral("Zoom level"));
        QCOMPARE(play->accessibleName(), zh ? QStringLiteral("播放") : QStringLiteral("Play"));
        if (QFile::exists(":/i18n/qtbase_zh_CN.qm")) {
            QCOMPARE(QCoreApplication::translate("QPlatformTheme", "Cancel"),
                     zh ? QStringLiteral("取消") : QStringLiteral("Cancel"));
        }
        const auto filter = MediaFiles::dialogFilter();
        QVERIFY(filter.contains("*.jpg *.jpeg"));
        QVERIFY(filter.endsWith(zh ? QStringLiteral(";;所有文件 (*)") : QStringLiteral(";;All files (*)")));

        QTemporaryDir dir;
        const auto name = QStringLiteral("照片 %1 & A.png");
        window.open(dir.filePath(name));
        auto heading = window.findChild<QLabel *>("heading");
        auto hint = window.findChild<QLabel *>("hint");
        QVERIFY(heading && hint);
        QCOMPARE(heading->text(), (zh ? QStringLiteral("无法打开 ") : QStringLiteral("Could not open ")) + name);
        QVERIFY(hint->text().startsWith(zh ? QStringLiteral("文件不存在或无法访问。")
                                           : QStringLiteral("The file does not exist or cannot be accessed.")));
    }

    void viewBar_data() { viewer_data(); }
    void viewBar()
    {
        QFETCH(QString, language);
        const UiTranslations translations(language);
        MainWindow window(translations.language());
        auto bar = window.findChild<ViewBar *>();
        auto format = window.findChild<QLabel *>("format");
        auto size = window.findChild<QLabel *>("fileSize");
        auto dimensions = window.findChild<QLabel *>("details");
        auto preview = window.findChild<QLabel *>("preview");
        QVERIFY(bar && format && size && dimensions && preview);
        window.show();
        bar->show();
        bar->resize(760, bar->height());
        bar->setFile("GIF", {16, 16}, 1, Alcor::MediaMode::Animation);
        QCOMPARE(format->text(), language == "zh_CN" ? QStringLiteral("GIF 动图") : QStringLiteral("GIF animation"));
        QCOMPARE(size->toolTip(), language == "zh_CN" ? QStringLiteral("1 字节") : QStringLiteral("1 byte"));
        bar->setFile("JPEG", {12192, 10832}, 107619272, Alcor::MediaMode::StillImage);
        bar->setPosition(1022, 2908);
        const auto status = MainWindow::tr("Preview (decoding limit reached)");
        bar->setPreview(status);
        QCOMPARE(dimensions->toolTip(), status);
        QVERIFY(bar->layout()->minimumSize().width() <= bar->width());
        bar->resize(1600, bar->height());
        QVERIFY(!preview->isHidden());
        QCOMPARE(preview->text(), status);
    }

    void workerErrors_data() { viewer_data(); }
    void workerErrors()
    {
        QFETCH(QString, language);
        const UiTranslations translations(language);
        QTemporaryDir dir;
        QFile gif(dir.filePath("tiny.gif"));
        QVERIFY(gif.open(QIODevice::WriteOnly));
        gif.write(QByteArray::fromBase64("R0lGODlhAQABAIAAAAAAAP///ywAAAAAAQABAAACAUwAOw=="));
        gif.close();
        const auto stamp = FileStamp::read(gif.fileName());
        const auto errors = QtConcurrent::run([stamp] {
            return QStringList{readImage(stamp, {}, 1).image.error,
                               Files::saveCopy(stamp, stamp, [] { return true; })};
        }).result();
        QCOMPARE(errors[0], language == "zh_CN" ? QStringLiteral("图片超出单次解码上限，无法读取完整像素。")
                                                 : QStringLiteral("The full image exceeds the decoding limit."));
        QVERIFY(errors[1].contains(language == "zh_CN" ? QStringLiteral("同一个文件") : QStringLiteral("same file")));
    }

    void manifestFallback()
    {
        QJsonObject command{{"id", "test.plugin.run"}, {"title", "Run"}, {"modes", QJsonArray{"video"}},
                            {"locations", QJsonArray{"viewer.context"}}};
        QJsonObject data{{"id", "test.plugin"}, {"name", "Sample"}, {"version", "1"},
                         {"commands", QJsonArray{command}}};
        QString error;
        const auto legacy = Plugins::Manifest::parse(data, "zh_CN", error);
        QVERIFY2(legacy, qPrintable(error));
        QCOMPARE(legacy->name, "Sample");
        QCOMPARE(legacy->commands.first().title, "Run");
        QJsonObject translation{{"name", "  "}, {"commands", QJsonObject{{"test.plugin.run", "运行"}}}};
        data["translations"] = QJsonObject{{"zh_CN", translation}};
        auto localized = Plugins::Manifest::parse(data, "zh_CN", error);
        QVERIFY(localized);
        QCOMPARE(localized->name, "Sample");
        QCOMPARE(localized->commands.first().title, QStringLiteral("运行"));
        const auto english = Plugins::Manifest::parse(data, "en", error);
        QVERIFY(english);
        QCOMPARE(english->commands.first().title, "Run");
        auto invalid = command;
        invalid.remove("title");
        data["commands"] = QJsonArray{invalid};
        QVERIFY(!Plugins::Manifest::parse(data, "zh_CN", error));
        data["commands"] = QJsonArray{command};
        translation["name"] = QStringLiteral("示例");
        translation["commands"] = QJsonObject{{"test.plugin.run", 42}};
        data["translations"] = QJsonObject{{"zh_CN", translation}};
        localized = Plugins::Manifest::parse(data, "zh_CN", error);
        QVERIFY(localized);
        QCOMPARE(localized->name, QStringLiteral("示例"));
        QCOMPARE(localized->commands.first().title, "Run");
        data.remove("name");
        QVERIFY(!Plugins::Manifest::parse(data, "zh_CN", error));
    }

#ifdef ALCOR_VIDEOFRAME_DIR
    void videoFramePlugin_data()
    {
        QTest::addColumn<QString>("language");
        QTest::addColumn<QString>("name");
        QTest::addColumn<QString>("title");
        QTest::addColumn<QString>("failure");
        QTest::addColumn<QString>("success");
        QTest::newRow("english") << QStringLiteral("en") << QStringLiteral("Copy Video Frame")
            << QStringLiteral("Copy Current Frame") << QStringLiteral("Could not copy the current video frame. E42")
            << QStringLiteral("Video frame copied to the clipboard");
        QTest::newRow("simplified") << QStringLiteral("zh_CN") << QStringLiteral("复制视频帧")
            << QStringLiteral("复制当前帧") << QStringLiteral("无法复制当前视频帧。E42")
            << QStringLiteral("已将视频帧复制到剪贴板");
        QTest::newRow("traditional") << QStringLiteral("zh_TW") << QStringLiteral("複製影片影格")
            << QStringLiteral("複製目前影格") << QStringLiteral("無法複製目前的影片影格。E42")
            << QStringLiteral("已將影片影格複製到剪貼簿");
        QTest::newRow("japanese") << QStringLiteral("ja") << QStringLiteral("動画フレームをコピー")
            << QStringLiteral("現在のフレームをコピー") << QStringLiteral("現在の動画フレームをコピーできませんでした。E42")
            << QStringLiteral("動画フレームをクリップボードにコピーしました");
    }

    void videoFramePlugin()
    {
        QFETCH(QString, language);
        QFETCH(QString, name);
        QFETCH(QString, title);
        QFETCH(QString, failure);
        QFETCH(QString, success);
        const UiTranslations translations(language);
        PluginManager manager(translations.language());
        manager.discover({ALCOR_VIDEOFRAME_DIR}, false);
        QAction *toggle = nullptr;
        for (auto entry : manager.switches()) {
            if (entry->objectName() == "org.alcorviewer.videoframe")
                toggle = entry;
        }
        QVERIFY(toggle && toggle->isChecked());
        toggle->setChecked(false);
        QCOMPARE(toggle->text(), name);
        const auto commands = manager.commands(Plugins::Location::Toolbar);
        QCOMPARE(commands.size(), 1);
        auto copy = commands.first();
        QCOMPARE(copy->objectName(), "org.alcorviewer.videoframe.copy");
        QCOMPARE(copy->text(), title);
        QVERIFY(!copy->isVisible());

        Alcor::Media video;
        video.mode = Alcor::MediaMode::Video;
        manager.update(Alcor::Event::Ready, video);
        toggle->setChecked(true);
        QVERIFY(copy->isVisible());
        QSignalSpy messages(&manager, &PluginManager::message);
        manager.setImageProvider([](PluginManager::ImageReply reply) { reply({}, "E42"); });
        copy->trigger();
        QCOMPARE(messages.size(), 1);
        QCOMPARE(messages.takeFirst().first().toString(), failure);
        // Enabling a plugin must not translate the same string elsewhere in the application.
        QCOMPARE(QCoreApplication::translate("Videoframe", "Video frame copied to the clipboard"),
                 "Video frame copied to the clipboard");
        if (QGuiApplication::platformName() == "offscreen") {
            QImage frame(2, 2, QImage::Format_RGB32);
            frame.fill(Qt::blue);
            manager.setImageProvider([frame](PluginManager::ImageReply reply) { reply(frame, {}); });
            copy->trigger();
            QCOMPARE(messages.size(), 1);
            QCOMPARE(messages.first().first().toString(), success);
            QCOMPARE(QGuiApplication::clipboard()->image(), frame);
        }
    }
#endif
};

QTEST_MAIN(I18nTests)
#include "i18n_tests.moc"
