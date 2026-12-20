#pragma once

#include <QWidget>
#include <QVideoFrame>

class QAudioOutput;
class QMediaPlayer;
class QVideoSink;
class QSlider;
class QToolButton;
class QLabel;

class Playback final : public QWidget {
    Q_OBJECT
public:
    explicit Playback(QWidget *parent = nullptr);
    ~Playback() override;
    void open(const QString &path);
    void stop();
    void toggle();
    bool playing() const;
    QMediaPlayer *player() const { return m_player; }

signals:
    void frameReady(const QVideoFrame &frame, QSize size);
    void failed(const QString &reason);
    void playingChanged(bool playing);

private:
    void syncControls();
    void updateTime(qint64 position);
    void updateVolume();
    void seek(int value);
    QMediaPlayer *m_player = nullptr;
    QAudioOutput *m_audio = nullptr;
    QVideoSink *m_sink = nullptr;
    QToolButton *m_play;
    QSlider *m_progress;
    QLabel *m_time;
    QToolButton *m_mute;
    QSlider *m_volume;
    QLabel *m_level;
    int m_lastVolume = 80;
    bool m_scrubbing = false;
    bool m_resume = false;
};
