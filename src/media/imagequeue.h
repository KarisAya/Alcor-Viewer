#pragma once

#include <QCache>
#include <QImage>
#include <QObject>
#include <QThreadPool>
#include <functional>
#include <memory>

#include "imagereader.h"

// A null target explicitly requests full resolution. A preview never satisfies it.
class ImageQueue final : public QObject {
    Q_OBJECT
public:
    static constexpr qint64 MiB = 1024 * 1024;
    using OpenReply = std::function<void(LoadedImage)>;
    using Reply = std::function<void(const ImageFrame&)>;
    explicit ImageQueue(QObject* parent = nullptr, qint64 budget = 192 * MiB);
    void open(const FileStamp& file, QSize target, OpenReply reply);
    void reset();
    void request(const FileStamp& file, QSize target, Reply reply);
    void prefetch(const QStringList& paths, QSize target);
    void forget(const QString& path);
    qsizetype cacheBytes() const {
        return m_cache.totalCost();
    }
    bool idle() const {
        return m_jobs.isEmpty() && m_waiting.isEmpty() && m_prefetch.isEmpty();
    }

private:
    struct Job {
        FileStamp file;
        QSize target;
        OpenReply opened;
        QList<Reply> replies;
        quint64 generation;
    };
    struct Entry {
        FileStamp file;
        LoadedImage loaded;
    };
    void schedule();
    void launch(const std::shared_ptr<Job>& job);
    std::shared_ptr<Job> findOrCreate(const FileStamp& file, QSize target);
    LoadedImage* cached(const FileStamp& file, QSize target);
    void store(const FileStamp& file, LoadedImage loaded);
    QCache<QString, Entry> m_cache{256 * MiB};
    QThreadPool m_pool;
    quint64 m_generation = 0;
    qint64 m_budget;
    QList<std::shared_ptr<Job>> m_jobs;
    QList<std::shared_ptr<Job>> m_waiting;
    QStringList m_prefetch;
    QStringList m_sequences;
    QSize m_prefetchSize;
};
