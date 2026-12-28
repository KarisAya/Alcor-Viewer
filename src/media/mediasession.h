#pragma once

#include <alcor/media.h>

#include <QFutureWatcher>

#include "animation.h"
#include "imagequeue.h"
#include "videoplayer.h"

class MediaSession final : public QObject {
    Q_OBJECT
public:
    using ImageReply = std::function<void(const QImage&, const QString&)>;
    explicit MediaSession(QObject* parent = nullptr);
    ~MediaSession() override;
    const Alcor::Media& media() const {
        return m_media;
    }
    const FileStamp& file() const {
        return m_file;
    }
    VideoPlayer& video() {
        return m_video;
    }
    bool preview() const {
        return m_media.isStillImage() && !m_still.full();
    }
    bool limited() const {
        return m_still.limited;
    }
    void open(QString path, QSize target);
    void clear();
    void togglePlayback();
    void updateView(const QTransform& transform, QSize viewport, qreal ratio);
    void prefetch(const QStringList& paths, QSize target);
    void requestImage(ImageReply reply);
    QString trash(QSize target);
    void saveCopy(const FileStamp& target);
    bool saving() const {
        return m_copy != nullptr;
    }

signals:
    void changed();
    void ready();
    void failed(const QString& reason);
    void message(const QString& text);
    void playingChanged();
    void imageFrame(const QImage& image, QSize original);
    void videoFrame(const QVideoFrame& frame, QSize size);
    void previewChanged();
    void savingChanged();

private:
    void cancelCopy();
    quint64 reset(QString path);
    void fail(const QString& reason);
    void present(Alcor::MediaMode mode, QSize size, bool playing);
    void setPlaying(bool playing);
    void refine();
    Alcor::Media m_media;
    FileStamp m_file;
    ImageFrame m_still;
    ImageQueue m_images;
    Animation m_animation;
    VideoPlayer m_video;
    QFutureWatcher<QString>* m_copy = nullptr;
    QTimer m_detailDelay;
    QSize m_desiredSize;
    QSize m_requestedSize;
};
