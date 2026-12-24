#pragma once

#include "media.h"
#include <QDir>
#include <QImage>
#include <QPainter>
#include <QVariant>
#include <QtPlugin>
#include <optional>

namespace Alcor {

// Available while configuring even a disabled plugin. Keys are scoped to its ID.
class PluginContext {
public:
    virtual ~PluginContext() = default;
    virtual QString uiLanguage() const = 0;
    virtual QString pluginDirectory() const = 0;
    virtual QVariant setting(const QString &key, const QVariant &fallback = {}) const = 0;
    virtual void setSetting(const QString &key, const QVariant &value) = 0;

    QString resourcePath(const QString &relativePath) const
    {
        const auto path = QDir::cleanPath(QDir::fromNativeSeparators(relativePath));
        if (path.isEmpty() || path == "." || path == ".." || path.startsWith("../") ||
            path.contains(':') || QDir::isAbsolutePath(path))
            return {};
        return QDir(pluginDirectory()).filePath(path);
    }
};

// All callbacks and host services run on the GUI thread. The host is valid only
// between activate() and deactivate(). Never retain the painter or a reference to Media.
class Host : public PluginContext {
public:
    virtual Media media() const = 0;
    virtual void invalidate(QRectF mediaRect = {}) = 0;
    virtual void notify(const QString &message) = 0;
    // Request the full still image or current native animation/video frame, without view transforms or overlays.
    // imageReady() may run immediately. Changing file or activation discards pending replies.
    virtual void requestImage(quint64 tag = 0) = 0;
};

enum class StandardAction { Copy, SelectAll, Escape };

struct MenuItem {
    QString id;
    QString title;
};

class Plugin {
public:
    virtual ~Plugin() = default;
    virtual void activate(Host &host) = 0;
    virtual void deactivate() = 0;
    virtual void execute(const QString &, bool) {}
    // The viewer owns the editor. Only applySettings commits changes. Return an error to keep editing.
    virtual QWidget *createSettingsWidget(const PluginContext &, QWidget *) { return nullptr; }
    virtual void restoreDefaults(QWidget *) {}
    virtual QString applySettings(PluginContext &, QWidget *) { return {}; }
    // Changed invalidates the old file. Other events require a matching media mode.
    virtual void onEvent(Event, const Media &) {}
    virtual void imageReady(quint64, const QImage &, const QString &) {}
    // Painter and pointer coordinates are in orientation-corrected source pixels.
    virtual void paint(QPainter &, const Media &) {}
    virtual std::optional<Qt::CursorShape> cursor(QPointF) const { return {}; }
    virtual bool press(QPointF) { return false; }
    virtual Qt::CursorShape dragCursor() const { return Qt::ClosedHandCursor; }
    virtual void drag(QPointF) {}
    virtual void release(bool /*cancelled*/) {}
    virtual bool doubleClick(QPointF) { return false; }
    virtual bool standardAction(StandardAction) { return false; }
    // Non-empty items replace the entire menu. A keyboard request has no point.
    // Selected IDs are delivered to execute() with checked == false.
    virtual QList<MenuItem> contextMenu(std::optional<QPointF>) const { return {}; }
};

} // namespace Alcor

#define ALCOR_PLUGIN_IID "org.alcorviewer.ViewerPlugin/0.1"
Q_DECLARE_INTERFACE(Alcor::Plugin, ALCOR_PLUGIN_IID)
