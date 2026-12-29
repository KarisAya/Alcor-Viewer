#include <QApplication>
#include <QDebug>
#include <QFileOpenEvent>
#include <QIcon>
#include <QLocale>
#include <QPointer>
#include <QStyleHints>
#include <cstdlib>

#include "startup.h"
#include "ui/window/mainwindow.h"

class ViewerApp final : public QApplication {
public:
    using QApplication::QApplication;
    QPointer<MainWindow> window;
    QString pendingPath;

    bool event(QEvent* event) override {
        if(event->type() == QEvent::FileOpen) {
            const auto path = static_cast<QFileOpenEvent*>(event)->file();
            if(window)
                window->open(path);
            else
                pendingPath = path;
            return true;
        }
        return QApplication::event(event);
    }
};

int main(int argc, char* argv[]) {
    ViewerApp app(argc, argv);
    app.styleHints()->setColorScheme(Qt::ColorScheme::Dark);
    QApplication::setOrganizationName("AlcorViewer");
    QApplication::setApplicationName("Alcor-Viewer");
    QApplication::setApplicationVersion("0.1.0");
#ifdef Q_OS_LINUX
    QApplication::setDesktopFileName(QStringLiteral(ALCOR_APP_ID));
#endif
    // Add the SVG first so Qt can scale it, with PNGs for deployments without Qt SVG.
    QIcon icon(QStringLiteral(":/icons/app.svg"));
    icon.addFile(QStringLiteral(":/icons/app-48.png"));
    icon.addFile(QStringLiteral(":/icons/app-256.png"));
    QApplication::setWindowIcon(icon);
    const auto options = parseStartupOptions(app.arguments(), QLocale::system().uiLanguages());
    if(!options.error.isEmpty()) {
        qWarning().noquote() << options.error;
        return EXIT_FAILURE;
    }
    const UiTranslations translations(options.language);
    MainWindow window(translations.language());
    app.window = &window;
    window.show();
    const auto path = options.file.isEmpty() ? app.pendingPath : options.file;
    if(!path.isEmpty()) window.open(path);
    return app.exec();
}
