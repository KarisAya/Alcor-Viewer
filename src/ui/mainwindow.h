#pragma once

#include "core/media.h"
#include "media/imagequeue.h"
#include "plugins/pluginmanager.h"
#include <QMainWindow>
#include <QTimer>

namespace Ui { class MainWindow; }
class Canvas;
class Playback;
class QLabel;

class MainWindow final : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;
    void open(const QString &path);
    const Alcor::Media &media() const { return m_media; }

protected:
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;
    void changeEvent(QEvent *event) override;

private:
    void setupActions();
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
    bool checkImage(quint64 serial);
    void imageCommand(const QString &id, quint64 serial);
    void fullImage(PluginManager::ImageReply reply);
    std::unique_ptr<Ui::MainWindow> ui;
    DirectoryIndex m_directory;
    ImageQueue m_images;
    PluginManager m_plugins;
    Alcor::Media m_media;
    FileStamp m_file;
    Decoded m_decoded;
    QTimer m_detailDelay;
    QSize m_requestedSize;
    Canvas *m_canvas = nullptr;
    Playback *m_playback = nullptr;
    QLabel *m_count = nullptr;
    QLabel *m_info = nullptr;
    QAction *m_previous = nullptr;
    QAction *m_next = nullptr;
    QAction *m_fit = nullptr;
    QAction *m_original = nullptr;
    QAction *m_fullscreen = nullptr;
    QAction *m_play = nullptr;
    QList<QAction *> m_imageActions;
    quint64 m_menuSerial = 0;
    bool m_wasMaximized = false;
};
