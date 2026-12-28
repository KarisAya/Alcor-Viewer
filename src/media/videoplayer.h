#pragma once

#include <QObject>
#include <QVideoFrame>

class QMediaPlayer;

class VideoPlayer final : public QObject {
    Q_OBJECT
public:
    void open(const QString& path);
    void stop();
    void toggle();
    void beginScrub();
    void endScrub();
    bool playing() const;
    bool scrubbing() const {
        return m_scrubbing;
    }
    QImage currentImage() const;

signals:
    void playerChanged(QMediaPlayer* player);
    void frameReady(const QVideoFrame& frame, QSize size);
    void failed(const QString& reason);
    void playingChanged(bool playing);

private:
    QMediaPlayer* m_player = nullptr;
    QVideoFrame m_frame;
    bool m_scrubbing = false;
    bool m_resume = false;
};
