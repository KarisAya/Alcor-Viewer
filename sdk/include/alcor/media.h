#pragma once

#include <QSize>
#include <QString>
#include <QTransform>
#include <optional>

namespace Alcor {

enum class MediaMode { StillImage, Animation, Video };
enum class Event { Changed, Ready, View, Playback };

struct Media {
    quint64 serial = 0;
    QString filePath;
    std::optional<MediaMode> mode;
    QSize pixelSize;
    bool playing = false;
    QTransform mediaToView;
    QSize viewport;

    bool ready() const {
        return mode.has_value();
    }
    bool isStillImage() const {
        return mode == MediaMode::StillImage;
    }
    bool isAnimation() const {
        return mode == MediaMode::Animation;
    }
    bool isVideo() const {
        return mode == MediaMode::Video;
    }
    bool canPlay() const {
        return isAnimation() || isVideo();
    }
    QPointF toMedia(QPointF point) const {
        return mediaToView.inverted().map(point);
    }
};

}  // namespace Alcor
