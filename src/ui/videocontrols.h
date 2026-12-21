#pragma once

#include <QFrame>
#include <QTimer>

class VideoPlayer;
class QMediaPlayer;
class QSlider;
class QToolButton;
class QLabel;

class VideoControls final : public QFrame {
    Q_OBJECT
public:
    VideoControls(VideoPlayer &video, QWidget *parent);
    ~VideoControls() override;
    void pointerMoved(QPoint position);

protected:
    bool eventFilter(QObject *object, QEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;

private:
    void bind(QMediaPlayer *player);
    void positionControls();
    void dismiss();
    void jump(qint64 delta);
    void syncControls();
    void updateTime(qint64 position);
    void updateVolume();
    void seek(int value);
    VideoPlayer &m_video;
    QMediaPlayer *m_player = nullptr;
    QToolButton *m_play;
    QToolButton *m_back;
    QToolButton *m_ahead;
    QSlider *m_progress;
    QLabel *m_time;
    QLabel *m_duration;
    QToolButton *m_mute;
    QToolButton *m_volumeIcon;
    QFrame *m_volumePanel;
    QTimer m_idle;
    QTimer m_closeVolume;
    QPoint m_pointer{-1, -1};
    QSlider *m_volume;
    QLabel *m_level;
    int m_lastVolume = 80;
};
