#pragma once

#include "framereader.h"
#include "imagequeue.h"
#include <QThread>
#include <QTimer>
#include <optional>

// One queued decode at a time. The timer and the decoder may finish in either order.
class Animation final : public QObject {
    Q_OBJECT
public:
    explicit Animation(QObject *parent = nullptr);
    ~Animation() override;
    void start(const FileStamp &file, const Decoded &first, qint64 budget);
    void stop();
    void toggle();
    bool playing() const { return m_playing; }
    const QImage &currentImage() const { return m_current; }

signals:
    void frameReady(const QImage &image);
    void playingChanged(bool playing);
    void failed(const QString &error);

private:
    struct Worker;
    void prepare(int delayMs);
    void advance();
    void setPlaying(bool playing);
    QThread m_thread;
    Worker *m_worker = nullptr;
    QTimer m_timer;
    FileStamp m_file;
    Decoded m_first;
    QImage m_current;
    std::optional<ImageFrame> m_next;
    quint64 m_generation = 0;
    qint64 m_budget = 0;
    int m_index = 0;
    int m_repeats = 0;
    int m_remaining = 0;
    bool m_playing = false;
    bool m_finished = false;
};
