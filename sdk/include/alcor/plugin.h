#pragma once

#include <QImage>
#include <QPainter>
#include <QTransform>
#include <QtPlugin>
#include <optional>

namespace Alcor {

// Keep the original API 1 values stable for existing extensions.
enum class Kind { None = 0, Image = 1, Video = 2, Animation = 3 };
enum class Event { Changed, Ready, View, Playback };

struct Media {
    quint64 serial = 0;
    QString filePath;
    Kind kind = Kind::None;
    QSize pixelSize;
    bool ready = false;
    bool playing = false;
    QTransform mediaToView;
    QSize viewport;

    bool isImage() const { return ready && kind == Kind::Image; }
    bool isAnimation() const { return ready && kind == Kind::Animation; }
    bool isVideo() const { return ready && kind == Kind::Video; }
    QPointF toMedia(QPointF point) const { return mediaToView.inverted().map(point); }
};

// All callbacks and host services run on the GUI thread. The host is valid only
// between activate() and deactivate(). Never retain the painter or a reference to Media.
class Host {
public:
    virtual ~Host() = default;
    virtual Media media() const = 0;
    virtual void invalidate(QRectF mediaRect = {}) = 0;
    virtual void notify(const QString &message) = 0;
    // Request the full still image or current native animation/video frame, without view transforms or overlays.
    // imageReady() may run immediately. Changing file or activation discards pending replies.
    virtual void requestImage(quint64 tag = 0) = 0;
};

class Plugin {
public:
    virtual ~Plugin() = default;
    virtual void activate(Host &host) = 0;
    virtual void deactivate() = 0;
    virtual void execute(const QString &command, bool checked) = 0;
    // Changed invalidates the old file. Other events require a command matching the current mode.
    virtual void onEvent(Event, const Media &) {}
    virtual void imageReady(quint64, const QImage &, const QString &) {}
    // Painter and pointer coordinates are in orientation-corrected source pixels.
    virtual void paint(QPainter &, const Media &) {}
    virtual std::optional<Qt::CursorShape> cursor(QPointF) const { return {}; }
    virtual bool press(QPointF) { return false; }
    virtual void drag(QPointF) {}
    virtual void release(bool /*cancelled*/) {}
};

} // namespace Alcor

#define ALCOR_PLUGIN_IID "org.alcorviewer.Plugin/1.0"
Q_DECLARE_INTERFACE(Alcor::Plugin, ALCOR_PLUGIN_IID)
