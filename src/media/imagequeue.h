#pragma once

#include "platform/files.h"
#include <QCache>
#include <QImage>
#include <QObject>
#include <QThreadPool>
#include <functional>
#include <memory>

struct Decoded {
    QImage pixels;
    QSize original;
    QString error;
    bool limited = false;
    int frameCount = 1;
    int delayMs = 0;
    int repeats = 0;
    bool animated() const { return frameCount > 1; }
    bool full() const { return !pixels.isNull() && pixels.size() == original; }
};

// A null target explicitly requests full resolution. A preview never satisfies it.
class ImageQueue final : public QObject {
    Q_OBJECT
public:
    static constexpr qint64 MiB = 1024 * 1024;
    using Reply = std::function<void(const Decoded &)>;
    explicit ImageQueue(QObject *parent = nullptr, qint64 budget = 192 * MiB);
    static Decoded decode(const FileStamp &file, QSize target, qint64 budget);
    void reset();
    void request(const FileStamp &file, QSize target, Reply reply);
    void prefetch(const QStringList &paths, QSize target);
    void forget(const QString &path);
    qint64 budget() const { return m_budget; }
    qsizetype cacheBytes() const { return m_cache.totalCost(); }
    bool idle() const { return m_jobs.isEmpty() && m_waiting.isEmpty() && m_prefetch.isEmpty(); }

private:
    struct Job {
        FileStamp file;
        QSize target;
        QList<Reply> replies;
        quint64 generation;
    };
    struct Entry {
        FileStamp file;
        Decoded image;
    };
    void schedule();
    void launch(const std::shared_ptr<Job> &job);
    Decoded *cached(const FileStamp &file, QSize target);
    void store(const FileStamp &file, const Decoded &decoded);
    QCache<QString, Entry> m_cache{256 * MiB};
    QThreadPool m_pool;
    quint64 m_generation = 0;
    qint64 m_budget;
    QList<std::shared_ptr<Job>> m_jobs;
    QList<std::shared_ptr<Job>> m_waiting;
    QStringList m_prefetch;
    QSize m_prefetchSize;
};
