#include "imagequeue.h"
#include "framereader.h"

#include <QFutureWatcher>
#include <QImageReader>
#include <QPixelFormat>
#include <QtConcurrentRun>
#include <cmath>

namespace {
QSize fit(QSize source, QSize target)
{
    if (target.isEmpty() || (source.width() <= target.width() && source.height() <= target.height()))
        return source;
    return source.scaled(target, Qt::KeepAspectRatio).expandedTo({1, 1});
}

Decoded failure(const QString &message)
{
    return {{}, {}, message, false};
}
}

ImageQueue::ImageQueue(QObject *parent, qint64 budget) : QObject(parent), m_budget(budget)
{
    m_pool.setMaxThreadCount(2);
    const int qtLimit = QImageReader::allocationLimit();
    if (qtLimit > 0)
        m_budget = std::min(m_budget, qtLimit * MiB);
}

Decoded ImageQueue::decode(const FileStamp &file, QSize target, qint64 budget)
{
    if (!file.current())
        return failure(QStringLiteral("文件已移走或发生变化。"));
    if (auto reader = FrameReader::open(file, budget)) {
        const auto first = reader->next();
        if (!first.error.isEmpty() || first.pixels.isNull())
            return failure(first.error.isEmpty() ? QStringLiteral("图片解码失败。") : first.error);
        if (!file.current())
            return failure(QStringLiteral("读取时文件已变化，请重新打开。"));
        return {first.pixels, first.pixels.size(), {}, false, first.count, first.delayMs, first.repeats};
    }
    QImageReader reader(file.path);
    reader.setAutoTransform(true);
    if (!reader.canRead())
        return failure(QStringLiteral("文件已损坏或缺少对应的图片解码器。%1").arg(reader.errorString()));
    const QSize raw = reader.size();
    if (raw.isEmpty())
        return failure(QStringLiteral("无法获取图片尺寸。"));
    const bool rotate = reader.transformation().testFlag(QImageIOHandler::TransformationRotate90);
    const QSize original = rotate ? raw.transposed() : raw;
    const auto format = reader.imageFormat();
    const int depth = format == QImage::Format_Invalid ? 32 : QImage::toPixelFormat(format).bitsPerPixel();
    const auto maxPixels = budget / std::max(4, (depth + 7) / 8);
    const qint64 area = qint64(raw.width()) * raw.height();
    const bool scalable = reader.supportsOption(QImageIOHandler::ScaledSize);
    const bool limited = area > maxPixels;
    const auto tooLarge = QStringLiteral("图片超出单次解码上限，无法读取完整像素。可使用“另存为”复制原文件。");
    if (limited && (target.isEmpty() || !scalable || maxPixels < 1))
        return failure(tooLarge);
    QSize wanted = original;
    if (scalable && !target.isEmpty() && (limited || area > 4 * 1024 * 1024)) {
        wanted = fit(original, target);
        if (qint64(wanted.width()) * wanted.height() > maxPixels) {
            const double factor = std::sqrt(double(maxPixels) / area);
            wanted = QSize(std::max(1, int(original.width() * factor)),
                           std::max(1, int(original.height() * factor)));
        }
        if (qint64(wanted.width()) * wanted.height() > maxPixels)
            return failure(tooLarge);
        if (wanted != original)
            reader.setScaledSize(rotate ? wanted.transposed() : wanted);
    }
    QImage pixels = reader.read();
    if (pixels.isNull())
        return failure(reader.errorString());
    if (pixels.sizeInBytes() > budget || (target.isEmpty() && pixels.size() != original))
        return failure(tooLarge);
    if (!file.current())
        return failure(QStringLiteral("读取时文件已变化，请重新打开。"));
    pixels.setDevicePixelRatio(1);
    return {pixels, original, {}, limited};
}

void ImageQueue::reset()
{
    ++m_generation;
    m_waiting.clear();
    m_prefetch.clear();
    for (const auto &job : std::as_const(m_jobs))
        job->replies.clear();
}

void ImageQueue::forget(const QString &path)
{
    m_cache.remove(path);
    m_prefetch.removeAll(path);
}

Decoded *ImageQueue::cached(const FileStamp &file, QSize target)
{
    auto entry = m_cache.object(file.path);
    if (!entry)
        return nullptr;
    if (entry->file != file) {
        m_cache.remove(file.path);
        return nullptr;
    }
    auto &image = entry->image;
    const auto size = fit(image.original, target);
    if (image.full() || (!target.isEmpty() && image.pixels.width() >= size.width() && image.pixels.height() >= size.height()))
        return &image;
    return nullptr;
}

void ImageQueue::store(const FileStamp &file, const Decoded &decoded)
{
    // One largest rendition per file subsumes all smaller requested sizes.
    if (auto entry = m_cache.object(file.path); entry && entry->file == file &&
        entry->image.pixels.width() >= decoded.pixels.width() && entry->image.pixels.height() >= decoded.pixels.height())
        return;
    m_cache.insert(file.path, new Entry{file, decoded}, decoded.pixels.sizeInBytes());
}

void ImageQueue::request(const FileStamp &file, QSize target, Reply reply)
{
    if (const auto hit = cached(file, target)) {
        const Decoded image = *hit;
        reply(image);
        return;
    }
    for (const auto &job : m_jobs + m_waiting) {
        if (job->file == file && job->target == target) {
            job->generation = m_generation;
            job->replies.append(std::move(reply));
            return;
        }
    }
    m_waiting.append(std::make_shared<Job>(Job{file, target, {std::move(reply)}, m_generation}));
    schedule();
}

void ImageQueue::prefetch(const QStringList &paths, QSize target)
{
    m_prefetch = paths;
    m_prefetchSize = target;
    schedule();
}

void ImageQueue::schedule()
{
    while (m_jobs.size() < 2 && !m_waiting.isEmpty())
        launch(m_waiting.takeFirst());
    if (!m_jobs.isEmpty())
        return;
    while (!m_prefetch.isEmpty()) {
        const auto file = FileStamp::read(m_prefetch.takeFirst());
        if (!file.valid() || cached(file, m_prefetchSize))
            continue;
        launch(std::make_shared<Job>(Job{file, m_prefetchSize, {}, m_generation}));
        break;
    }
}

void ImageQueue::launch(const std::shared_ptr<Job> &job)
{
    m_jobs.append(job);
    auto watcher = new QFutureWatcher<Decoded>(this);
    connect(watcher, &QFutureWatcher<Decoded>::finished, this, [this, job, watcher] {
        watcher->deleteLater();
        m_jobs.removeOne(job);
        const auto decoded = watcher->result();
        if (job->generation == m_generation) {
            if (!decoded.pixels.isNull())
                store(job->file, decoded);
            for (const auto &reply : std::as_const(job->replies)) {
                if (job->generation != m_generation)
                    break;
                reply(decoded);
            }
        }
        schedule();
    });
    watcher->setFuture(QtConcurrent::run(&m_pool, &ImageQueue::decode, job->file, job->target, m_budget));
}
