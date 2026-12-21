#include "mediasession.h"
#include "core/directoryindex.h"
#include <QDir>
#include <QtConcurrentRun>
#include <utility>

using Alcor::MediaMode;

MediaSession::MediaSession(QObject *parent) : QObject(parent)
{
    m_detailDelay.setSingleShot(true);
    m_detailDelay.setInterval(140);
    connect(&m_detailDelay, &QTimer::timeout, this, &MediaSession::refine);
    connect(&m_animation, &Animation::failed, this, &MediaSession::fail);
    connect(&m_animation, &Animation::frameReady, this,
            [this](const QImage &image) { emit imageFrame(image, image.size()); });
    connect(&m_animation, &Animation::playingChanged, this, &MediaSession::setPlaying);
    connect(&m_video, &VideoPlayer::failed, this, &MediaSession::fail);
    connect(&m_video, &VideoPlayer::playingChanged, this, &MediaSession::setPlaying);
    connect(&m_video, &VideoPlayer::frameReady, this, [this](const QVideoFrame &frame, QSize size) {
        const auto serial = m_media.serial;
        emit videoFrame(frame, size);
        if (serial == m_media.serial && (!m_media.ready() || size != m_media.pixelSize))
            present(MediaMode::Video, size, m_video.playing());
    });
}

MediaSession::~MediaSession()
{
    cancelCopy();
    m_video.stop();
}

void MediaSession::cancelCopy()
{
    if (auto copy = std::exchange(m_copy, nullptr))
        copy->cancel();
}

quint64 MediaSession::reset(QString path)
{
    cancelCopy();
    m_detailDelay.stop();
    m_images.reset();
    m_animation.stop();
    m_video.stop();
    m_still = {};
    m_desiredSize = {};
    m_requestedSize = {};
    const auto serial = m_media.serial + 1;
    m_media = {};
    m_media.serial = serial;
    m_file = path.isEmpty() ? FileStamp{} : FileStamp::read(path);
    m_media.filePath = m_file.path;
    emit changed();
    return serial;
}

void MediaSession::clear()
{
    reset({});
}

void MediaSession::open(QString path, QSize target)
{
    const auto serial = reset(std::move(path));
    if (m_media.serial != serial)
        return;
    if (!m_file.valid())
        return fail(tr("The file does not exist or cannot be accessed."));
    switch (MediaFiles::candidate(m_file.path)) {
    case MediaFiles::Candidate::Unsupported:
        return fail(tr("This file type is not supported."));
    case MediaFiles::Candidate::Video:
        return m_video.open(m_file.path);
    case MediaFiles::Candidate::Picture:
        break;
    }
    m_images.open(m_file, target, [this, serial](LoadedImage loaded) {
        const auto &image = loaded.image;
        if (image.pixels.isNull())
            return fail(image.error);
        if (!m_file.current())
            return fail(tr("The file has changed. Reopen the file."));
        if (loaded.sequence) {
            m_animation.start(m_file, std::move(loaded));
            const auto &first = m_animation.currentImage();
            emit imageFrame(first, first.size());
            if (m_media.serial == serial)
                present(MediaMode::Animation, first.size(), m_animation.playing());
        } else {
            m_still = std::move(loaded.image);
            emit imageFrame(m_still.pixels, m_still.original);
            if (m_media.serial != serial)
                return;
            present(MediaMode::StillImage, m_still.original, false);
            if (m_media.serial == serial && limited())
                emit message(tr("Showing a preview because the full image exceeds the decoding limit. "
                                "Use Save As to copy the original file."));
        }
    });
}

void MediaSession::fail(const QString &reason)
{
    if (m_media.ready()) {
        const auto serial = reset(m_media.filePath);
        if (serial != m_media.serial)
            return;
    } else {
        m_video.stop();
    }
    emit failed(reason);
}

void MediaSession::present(MediaMode mode, QSize size, bool playing)
{
    m_media.pixelSize = size;
    m_media.mode = mode;
    m_media.playing = playing;
    emit ready();
}

void MediaSession::setPlaying(bool playing)
{
    if (!m_media.canPlay() || m_media.playing == playing)
        return;
    m_media.playing = playing;
    emit playingChanged();
}

void MediaSession::togglePlayback()
{
    if (m_media.isAnimation())
        m_animation.toggle();
    else if (m_media.isVideo())
        m_video.toggle();
}

void MediaSession::updateView(const QTransform &transform, QSize viewport, qreal ratio)
{
    m_media.mediaToView = transform;
    m_media.viewport = viewport;
    if (!preview())
        return;
    const auto desired = m_still.original * std::min(1.0, ratio);
    if (desired != m_desiredSize) {
        m_desiredSize = desired;
        m_detailDelay.start();
    }
}

void MediaSession::refine()
{
    if (!preview() || m_desiredSize.isEmpty())
        return;
    const auto size = m_still.pixels.size();
    if (m_desiredSize.width() <= size.width() + 1 && m_desiredSize.height() <= size.height() + 1)
        return;
    if (m_requestedSize.width() >= m_desiredSize.width() && m_requestedSize.height() >= m_desiredSize.height())
        return;
    m_requestedSize = m_desiredSize;
    m_images.request(m_file, m_requestedSize, [this](const ImageFrame &image) {
        if (!image.error.isEmpty()) {
            m_requestedSize = {};
            emit message(tr("Still showing the preview. %1").arg(image.error));
            return;
        }
        if (!m_file.current()) {
            emit message(tr("The file has changed. Reopen the file."));
            return;
        }
        if (image.pixels.width() > m_still.pixels.width() || image.pixels.height() > m_still.pixels.height()) {
            m_still = image;
            emit imageFrame(image.pixels, image.original);
            emit previewChanged();
        }
        if (image.limited)
            emit message(tr("The decoding limit was reached. The preview is still displayed."));
    });
}

void MediaSession::prefetch(const QStringList &paths, QSize target)
{
    if (m_media.isStillImage() || m_media.isAnimation())
        m_images.prefetch(paths, target);
}

void MediaSession::requestImage(ImageReply reply)
{
    if (!m_media.ready())
        return;
    if (m_media.isStillImage() && !m_still.full()) {
        m_images.request(m_file, {}, [this, reply = std::move(reply)](const ImageFrame &image) {
            if (!m_file.current())
                return reply({}, tr("The file has changed. Reopen the file."));
            reply(image.pixels, image.error);
        });
        return;
    }
    if (m_media.isStillImage() && !m_file.current())
        return reply({}, tr("The file has changed. Reopen the file."));
    const QImage image = m_media.isVideo()       ? m_video.currentImage()
                         : m_media.isAnimation() ? m_animation.currentImage()
                                                 : m_still.pixels;
    reply(image, image.isNull() ? tr("Could not read the current frame.") : QString{});
}

void MediaSession::saveCopy(const FileStamp &target)
{
    if (saving() || !m_media.ready())
        return;
    auto watcher = new QFutureWatcher<QString>(this);
    m_copy = watcher;
    connect(watcher, &QFutureWatcher<QString>::finished, this, [this, watcher, path = target.path] {
        watcher->deleteLater();
        if (m_copy != watcher)
            return;
        m_copy = nullptr;
        const auto error = watcher->result();
        emit savingChanged();
        emit message(error.isEmpty() ? tr("Copy saved to %1").arg(QDir::toNativeSeparators(path)) : error);
    });
    watcher->setFuture(QtConcurrent::run([source = m_file, target](QPromise<QString> &promise) {
        const auto error = Files::saveCopy(source, target, [&promise] { return !promise.isCanceled(); });
        promise.addResult(error);
    }));
    emit savingChanged();
}

QString MediaSession::trash(QSize target)
{
    if (saving())
        return tr("Wait for the copy to finish saving before deleting the file.");
    if (!m_media.ready() || !m_file.current())
        return tr("The original file changed. The operation was canceled.");
    const auto source = m_file;
    // Windows requires the player to release its handle before recycling the file.
    m_video.stop();
    m_animation.stop();
    const auto error = Files::trash(source);
    if (!error.isEmpty()) {
        if (m_media.canPlay())
            open(source.path, target);
        return error;
    }
    m_images.forget(source.path);
    clear();
    return {};
}
