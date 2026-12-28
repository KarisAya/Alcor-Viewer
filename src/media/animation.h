#pragma once

#include <QElapsedTimer>
#include <QThreadPool>
#include <QTimer>
#include <optional>

#include "imagereader.h"

class Animation final : public QObject {
    Q_OBJECT
public:
    explicit Animation(QObject* parent = nullptr);
    void start(const FileStamp& file, LoadedImage loaded);
    void stop();
    void toggle();
    bool playing() const {
        return m_playing;
    }
    const QImage& currentImage() const {
        return m_current;
    }

signals:
    void frameReady(const QImage& image);
    void playingChanged(bool playing);
    void failed(const QString& error);

private:
    void prepare(int delayMs);
    void advance();
    void setPlaying(bool playing);
    bool lastFrame() const {
        return m_index + 1 == m_count && !m_repeats;
    }

    QThreadPool m_pool;
    QTimer m_timer;
    QElapsedTimer m_checked;
    FileStamp m_file;
    std::shared_ptr<FrameReader> m_reader;
    QImage m_current;
    std::optional<ImageFrame> m_next;
    quint64 m_generation = 0;
    int m_count = 0;
    int m_index = 0;
    int m_repeats = 0;
    int m_remaining = 0;
    bool m_playing = false;
    bool m_finished = false;
};
