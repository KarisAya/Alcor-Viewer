#pragma once

#include <QDir>
#include <QImage>
#include <QList>
#include <QMap>
#include <QPainter>
#include <QVariant>
#include <QtPlugin>
#include <functional>
#include <optional>
#include <utility>

#include "dialog.h"
#include "registry.h"

namespace Alcor {

// Available while configuring even a disabled plugin. Keys are scoped to its ID.
class PluginContext {
public:
    virtual ~PluginContext() = default;
    virtual QString uiLanguage() const = 0;
    virtual QString pluginDirectory() const = 0;
    virtual QVariant setting(const QString& key, const QVariant& fallback = {}) const = 0;
    virtual void setSetting(const QString& key, const QVariant& value) = 0;

    QString resourcePath(const QString& relativePath) const {
        const auto path = QDir::cleanPath(QDir::fromNativeSeparators(relativePath));
        if(path.isEmpty() || path == "." || path == ".." || path.startsWith("../") || path.contains(':') ||
            QDir::isAbsolutePath(path))
            return {};
        return QDir(pluginDirectory()).filePath(path);
    }
};

enum class StandardAction { Copy, SelectAll, Escape };

struct SettingOption {
    QVariant value;
    QString label;
};

struct Setting {
    enum class Type { Group, Boolean, Integer, Number, Choice, String, File, Directory, Color };

    Type type = Type::String;
    QString key;
    QString label;
    QString description;
    QVariant defaultValue;
    QVariant minimum;
    QVariant maximum;
    QVariant step;
    int decimals = 2;
    QString suffix;
    bool slider = false;
    QString fileFilter;
    QList<SettingOption> options;
    QString placeholder;
};

using SettingsSchema = QList<Setting>;
using SettingsValues = QMap<QString, QVariant>;

struct FormRequest {
    QString title;
    QString acceptText;
    SettingsSchema fields;
    SettingsValues initialValues;
    bool mediaBound = false;
};

using FormValidator = std::function<QString(const SettingsValues&)>;
using FormCompletion = std::function<void(std::optional<SettingsValues>)>;

// All callbacks and host services run on the GUI thread. The host is valid only
// between activate() and deactivate(). Never retain the painter or a reference to Media.
class Host : public PluginContext {
public:
    virtual Media media() const = 0;
    virtual void invalidate(QRectF mediaRect = {}) = 0;
    virtual void notify(const QString& message) = 0;
    // Request the full still image or current native animation/video frame, without view transforms or overlays.
    // imageReady() may run immediately. Changing file or activation discards pending replies.
    virtual void requestImage(quint64 tag = 0) = 0;
    // Opens a host-owned modal form and returns its ID, or zero if it cannot be opened.
    // Validation returns an error message or an empty string. Completion receives nullopt
    // on cancellation. Media-bound forms close on media change. Deactivation discards callbacks.
    virtual quint64 openForm(const FormRequest& request, FormValidator validate, FormCompletion complete) = 0;
    virtual void closeForm(quint64 id) = 0;
    // Custom content is optional. Only plugins creating widgets need to link Qt6::Widgets.
    virtual DialogHost& dialogs() = 0;
};

class Plugin {
public:
    virtual ~Plugin() = default;
    // The registry is only valid during activate(). The host owns the resulting commands.
    virtual void activate(Host& host, PluginRegistry& registry) = 0;
    virtual void deactivate() = 0;
    // Declarative settings need no Qt Widgets dependency. The viewer
    // owns editing and persistence, then calls settingsChanged after a commit.
    virtual SettingsSchema settings(const PluginContext&) {
        return {};
    }
    virtual QString validateSettings(const PluginContext&, const SettingsValues&) const {
        return {};
    }
    virtual void settingsChanged(PluginContext&, const SettingsValues&) {}
    // Changed invalidates the old file. Other events require a matching media mode.
    virtual void onEvent(Event, const Media&) {}
    virtual void imageReady(quint64, const QImage&, const QString&) {}
    // Painter and pointer coordinates are in orientation-corrected source pixels.
    virtual void paint(QPainter&, const Media&) {}
    virtual std::optional<Qt::CursorShape> cursor(QPointF) const {
        return {};
    }
    virtual bool press(QPointF) {
        return false;
    }
    virtual Qt::CursorShape dragCursor() const {
        return Qt::ClosedHandCursor;
    }
    virtual void drag(QPointF) {}
    virtual void release(bool /*cancelled*/) {}
    virtual bool doubleClick(QPointF) {
        return false;
    }
    virtual bool standardAction(StandardAction) {
        return false;
    }
    // Return registered commands to replace the default menu for this invocation.
    // An empty result passes the request on. Keyboard requests have no point.
    virtual QList<MenuItem> overrideContextMenu(std::optional<QPointF>) const {
        return {};
    }
};

}  // namespace Alcor

#define ALCOR_PLUGIN_IID "org.alcorviewer.ViewerPlugin/0.5"
Q_DECLARE_INTERFACE(Alcor::Plugin, ALCOR_PLUGIN_IID)
