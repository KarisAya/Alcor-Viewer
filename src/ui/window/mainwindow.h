#pragma once

#include <QMainWindow>
#include <QTimer>

#include "files/directoryindex.h"
#include "media/mediasession.h"
#include "plugins/pluginmanager.h"
#include "ui/dialog.h"

namespace Ui {
class MainWindow;
}
class Canvas;
class VideoControls;
class QLabel;
class QToolButton;
class ViewBar;

class MainWindow final : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(const QString& uiLanguage = QStringLiteral("en"), QWidget* parent = nullptr);
    ~MainWindow() override;
    void open(const QString& path);
    const Alcor::Media& media() const {
        return m_session.media();
    }

protected:
#ifdef Q_OS_WIN
    bool nativeEvent(const QByteArray& eventType, void* message, qintptr* result) override;
#endif
    bool eventFilter(QObject* obj, QEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    void changeEvent(QEvent* event) override;

private:
#ifdef Q_OS_WIN
    void setupWindowButtons();
#endif
    void setupActions();
    void updateWelcomeIcon();
    void updateCaption();
    void positionOverlays();
    void showNavigation();
    void updateChrome();
    void setupPlugins();
    void chooseFile();
    void navigate(int step);
    void load(const QString& path);
    void showSource();
    void fail(const QString& reason);
    void ready();
    void refresh();
    void updateView();
    void syncView();
    void prefetch();
    QSize targetSize() const;
    void notify(const QString& text);
    void toggleFullscreen();
    void contextMenu(QPoint pos, std::optional<QPointF> mediaPoint);
    bool checkFile(quint64 serial);
    void copyFile();
    void saveAs();
    void trash();
    void printFile();
    std::unique_ptr<Ui::MainWindow> ui;
    QString m_welcomeHint;
    DirectoryIndex m_directory;
    MediaSession m_session;
    PluginManager m_plugins;
    DialogService m_dialogs{this};
    Canvas* m_canvas = nullptr;
    VideoControls* m_controls = nullptr;
    QLabel* m_caption = nullptr;
    QLabel* m_notice = nullptr;
    QTimer m_noticeTimer;
    QToolButton* m_back = nullptr;
    QToolButton* m_forward = nullptr;
    QToolButton* m_maximize = nullptr;
    ViewBar* m_footer = nullptr;
    QPoint m_pointer{-1, -1};
    QAction* m_previous = nullptr;
    QAction* m_next = nullptr;
    QAction* m_fit = nullptr;
    QAction* m_original = nullptr;
    QAction* m_zoomIn = nullptr;
    QAction* m_zoomOut = nullptr;
    QAction* m_fullscreen = nullptr;
    QAction* m_play = nullptr;
    QAction* m_copy = nullptr;
    QAction* m_animationPlay = nullptr;
    QAction* m_saveAs = nullptr;
    QAction* m_trash = nullptr;
    QList<QAction*> m_fileActions;
    quint64 m_menuSerial = 0;
    bool m_wasMaximized = false;
};
