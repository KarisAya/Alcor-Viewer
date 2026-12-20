#include "ui/mainwindow.h"
#include <QApplication>
#include <QFileOpenEvent>
#include <QPointer>
#include <QLibraryInfo>
#include <QTranslator>
#include <QStyleHints>

class ViewerApp final : public QApplication {
public:
    using QApplication::QApplication;
    QPointer<MainWindow> window;
    QString pendingPath;

    bool event(QEvent *event) override
    {
        if (event->type() == QEvent::FileOpen) {
            const auto path = static_cast<QFileOpenEvent *>(event)->file();
            if (window)
                window->open(path);
            else
                pendingPath = path;
            return true;
        }
        return QApplication::event(event);
    }
};

int main(int argc, char *argv[])
{
    ViewerApp app(argc, argv);
    app.styleHints()->setColorScheme(Qt::ColorScheme::Dark);
    QApplication::setOrganizationName("AlcorViewer");
    QApplication::setApplicationName("Alcor-Viewer");
    QApplication::setApplicationVersion("0.1.0");
    QTranslator translations;
    if (translations.load("qtbase_zh_CN", QLibraryInfo::path(QLibraryInfo::TranslationsPath)))
        app.installTranslator(&translations);
    MainWindow window;
    app.window = &window;
    window.show();
    const auto path = app.arguments().value(1, app.pendingPath);
    if (!path.isEmpty())
        window.open(path);
    return app.exec();
}
