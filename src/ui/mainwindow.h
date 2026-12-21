#pragma once

#include "core/media.h"
#include "media/animation.h"
#include "plugins/pluginmanager.h"
#include <QMainWindow>
#include <QTimer>

namespace Ui { class MainWindow; }
class Canvas;
class Playback;
class QLabel;
class QToolButton;
class ViewBar;

class MainWindow final : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;
    void open(const QString &path);
    const Alcor::Media &media() const { return m_media; }

protected:
#ifdef Q_OS_WIN
    bool nativeEvent(const QByteArray &eventType, void *message, qintptr *result) override;
#endif
    bool eventFilter(QObject *obj, QEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;
    void changeEvent(QEvent *event) override;

private:
#ifdef Q_OS_WIN
    void setupWindowButtons();
#endif
    void setupActions();
    void updateCaption();
    void positionOverlays();
    void showNavigation();
    void updateChrome();
    void setupPlugins();
    void chooseFile();
    void navigate(int step);
    void load(const QString &path);
    void reset();
    void fail(const QString &reason);
    void ready(QSize size);
    void refresh();
    void updateView();
    void refine();
    void prefetch();
    QSize targetSize() const;
    void notify(const QString &text);
    void toggleFullscreen();
    void contextMenu(QPoint pos);
    bool checkFile(quint64 serial);
    void fileCommand(const QString &id, quint64 serial);
    void fullImage(PluginManager::ImageReply reply);
    std::unique_ptr<Ui::MainWindow> ui;
    DirectoryIndex m_directory;
    ImageQueue m_images;
    Animation m_animation;
    PluginManager m_plugins;
    Alcor::Media m_media;
    FileStamp m_file;
    Decoded m_decoded;
    QTimer m_detailDelay;
    QSize m_requestedSize;
    Canvas *m_canvas = nullptr;
    Playback *m_playback = nullptr;
    QLabel *m_caption = nullptr;
    QLabel *m_notice = nullptr;
    QTimer m_noticeTimer;
    QToolButton *m_back = nullptr;
    QToolButton *m_forward = nullptr;
    QToolButton *m_maximize = nullptr;
    ViewBar *m_footer = nullptr;
    QPoint m_pointer{-1, -1};
    QAction *m_previous = nullptr;
    QAction *m_next = nullptr;
    QAction *m_fit = nullptr;
    QAction *m_original = nullptr;
    QAction *m_zoomIn = nullptr;
    QAction *m_zoomOut = nullptr;
    QAction *m_fullscreen = nullptr;
    QAction *m_play = nullptr;
    QAction *m_animationPlay = nullptr;
    QList<QAction *> m_fileActions;
    quint64 m_menuSerial = 0;
    bool m_wasMaximized = false;
};
