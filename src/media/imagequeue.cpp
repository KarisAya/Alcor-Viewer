#include "imagequeue.h"

#include <QFutureWatcher>
#include <QImageReader>
#include <QtConcurrentRun>

ImageQueue::ImageQueue(QObject *parent, qint64 budget) : QObject(parent), m_budget(budget)
{
    m_pool.setMaxThreadCount(2);
    const int qtLimit = QImageReader::allocationLimit();
    if (qtLimit > 0)
        m_budget = std::min(m_budget, qtLimit * MiB);
}

void ImageQueue::reset()
{
    ++m_generation;
    m_waiting.clear();
    m_prefetch.clear();
    for (const auto &job : std::as_const(m_jobs)) {
        job->opened = {};
        job->replies.clear();
    }
}

void ImageQueue::forget(const QString &path)
{
    m_cache.remove(path);
    m_prefetch.removeAll(path);
    m_sequences.removeAll(path);
}

LoadedImage *ImageQueue::cached(const FileStamp &file, QSize target)
{
    auto entry = m_cache.object(file.path);
    if (!entry)
        return nullptr;
    if (entry->file != file) {
        m_cache.remove(file.path);
        return nullptr;
    }
    const auto &image = entry->loaded.image;
    const auto size = fittedSize(image.original, target);
    if (image.full() ||
        (!target.isEmpty() && image.pixels.width() >= size.width() && image.pixels.height() >= size.height()))
        return &entry->loaded;
    return nullptr;
}

void ImageQueue::store(const FileStamp &file, LoadedImage loaded)
{
    const auto &image = loaded.image;
    if (auto entry = m_cache.object(file.path); entry && entry->file == file &&
                                                entry->loaded.image.pixels.width() >= image.pixels.width() &&
                                                entry->loaded.image.pixels.height() >= image.pixels.height())
        return;
    const auto bytes = image.pixels.sizeInBytes();
    const auto cost = loaded.sequence ? file.bytes + 3 * bytes : bytes;
    m_sequences.removeAll(file.path);
    const bool sequence = bool(loaded.sequence);
    if (m_cache.insert(file.path, new Entry{file, std::move(loaded)}, cost) && sequence)
        m_sequences.append(file.path);
}

std::shared_ptr<ImageQueue::Job> ImageQueue::findOrCreate(const FileStamp &file, QSize target)
{
    for (const auto *jobs : {&m_jobs, &m_waiting}) {
        for (const auto &job : *jobs) {
            if (job->file == file && job->target == target) {
                job->generation = m_generation;
                return job;
            }
        }
    }
    auto job = std::make_shared<Job>(Job{file, target, {}, {}, m_generation});
    m_waiting.append(job);
    return job;
}

void ImageQueue::open(const FileStamp &file, QSize target, OpenReply reply)
{
    if (auto hit = cached(file, target)) {
        // A prefetched decoder has one owner. Stills can be shared indefinitely.
        LoadedImage result{hit->image, std::move(hit->sequence)};
        if (result.sequence)
            forget(file.path);
        reply(std::move(result));
        return;
    }
    findOrCreate(file, target)->opened = std::move(reply);
    schedule();
}

void ImageQueue::request(const FileStamp &file, QSize target, Reply reply)
{
    if (const auto hit = cached(file, target)) {
        const auto image = hit->image;
        reply(image);
        return;
    }
    findOrCreate(file, target)->replies.append(std::move(reply));
    schedule();
}

void ImageQueue::prefetch(const QStringList &paths, QSize target)
{
    // Decoders may hold their own buffers and threads. Only keep immediate neighbours.
    m_sequences.removeIf([&](const QString &path) {
        if (paths.contains(path))
            return false;
        m_cache.remove(path);
        return true;
    });
    m_prefetch = paths;
    m_prefetchSize = target;
    schedule();
}

void ImageQueue::schedule()
{
    while (m_jobs.size() < m_pool.maxThreadCount() && !m_waiting.isEmpty())
        launch(m_waiting.takeFirst());
    if (!m_jobs.isEmpty())
        return;
    while (!m_prefetch.isEmpty()) {
        const auto file = FileStamp::read(m_prefetch.takeFirst());
        if (!file.valid() || cached(file, m_prefetchSize))
            continue;
        launch(std::make_shared<Job>(Job{file, m_prefetchSize, {}, {}, m_generation}));
        break;
    }
}

void ImageQueue::launch(const std::shared_ptr<Job> &job)
{
    m_jobs.append(job);
    auto watcher = new QFutureWatcher<LoadedImage>(this);
    connect(watcher, &QFutureWatcher<LoadedImage>::finished, this, [this, job, watcher] {
        watcher->deleteLater();
        m_jobs.removeOne(job);
        if (job->generation == m_generation) {
            auto loaded = watcher->future().takeResult();
            const auto decoded = loaded.image;
            if (!decoded.pixels.isNull() && !loaded.sequence)
                store(job->file, {decoded, {}});
            if (job->opened)
                job->opened(std::move(loaded));
            else if (loaded.sequence && job->replies.isEmpty())
                store(job->file, std::move(loaded));
            for (const auto &reply : std::as_const(job->replies)) {
                if (job->generation != m_generation)
                    break;
                reply(decoded);
            }
        }
        schedule();
    });
    watcher->setFuture(QtConcurrent::run(&m_pool, &readImage, job->file, job->target, m_budget));
}
