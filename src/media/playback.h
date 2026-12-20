#pragma once

#include <QFrame>
#include <QTimer>
#include <QVideoFrame>

class QAudioOutput;
class QMediaPlayer;
class QVideoSink;
class QSlider;
class QToolButton;
class QLabel;

class Playback final : public QFrame {
    Q_OBJECT
public:
    explicit Playback(QWidget *parent);
    ~Playback() override;
    void open(const QString &path);
    void stop();
    void toggle();
    void pointerMoved(QPoint position);
    bool playing() const;
    QMediaPlayer *player() const { return m_player; }

signals:
    void frameReady(const QVideoFrame &frame, QSize size);
    void failed(const QString &reason);
    void playingChanged(bool playing);

protected:
    bool eventFilter(QObject *object, QEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;

private:
    void positionControls();
    void dismiss();
    void jump(qint64 delta);
    void syncControls();
    void updateTime(qint64 position);
    void updateVolume();
    void seek(int value);
    QMediaPlayer *m_player = nullptr;
    QAudioOutput *m_audio = nullptr;
    QVideoSink *m_sink = nullptr;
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
    bool m_scrubbing = false;
    bool m_resume = false;
};
