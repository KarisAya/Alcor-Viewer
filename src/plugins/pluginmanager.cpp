#include "pluginmanager.h"

#include <QCryptographicHash>
#include <QDir>
#include <QJsonArray>
#include <QJsonObject>
#include <QPluginLoader>
#include <QPointer>
#include <QRegularExpression>
#include <QSettings>
#include <QSet>
#include <algorithm>
#include <utility>

namespace {
QString fingerprint(const QString &path)
{
    QFile file(path);
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!file.open(QIODevice::ReadOnly) || !hash.addData(&file))
        return {};
    return QString::fromLatin1(hash.result().toHex());
}

struct Command {
    QAction *action;
    int order;
    QStringList locations;
    QString when;
};
}

struct PluginManager::Extension final : Alcor::Host {
    explicit Extension(PluginManager *manager, const QString &file) : owner(manager), loader(file) {}
    PluginManager *owner;
    QPluginLoader loader;
    QString id;
    QString digest;
    QAction *toggle = nullptr;
    Alcor::Plugin *instance = nullptr;
    QList<Command> commands;
    quint64 activation = 0;

    bool available() const
    {
        return instance && std::any_of(commands.cbegin(), commands.cend(), [](const Command &command) {
            return command.action->isVisible();
        });
    }

    Alcor::Media media() const override { return owner->m_media; }
    void invalidate(QRectF rect) override { emit owner->repaintRequested(rect); }
    void notify(const QString &text) override { emit owner->message(text); }
    void requestImage(quint64 tag) override
    {
        if (!owner->m_provider || !owner->m_media.isImage() || !instance)
            return;
        owner->m_provider([this, guard = QPointer<PluginManager>(owner), tag,
                           generation = activation, serial = owner->m_media.serial]
                          (const QImage &image, const QString &error) {
            if (guard && instance && generation == activation && serial == owner->m_media.serial && owner->m_media.isImage())
                instance->imageReady(tag, image, error);
        });
    }
};

PluginManager::PluginManager(QObject *parent) : QObject(parent) {}
PluginManager::~PluginManager() { shutdown(); }

void PluginManager::discover(const QStringList &directories, bool remember)
{
    m_remember = remember;
    QSet<QString> ids, commandIds, paths;
    for (const auto &extension : m_extensions) {
        ids.insert(extension->id);
        paths.insert(extension->loader.fileName());
        for (const auto &command : std::as_const(extension->commands))
            commandIds.insert(command.action->objectName());
    }
    const QRegularExpression identifier("^[a-zA-Z][a-zA-Z0-9_-]*(\\.[a-zA-Z0-9_-]+)+$");
    for (const auto &directory : directories) {
        for (const auto &file : QDir(directory).entryInfoList(QDir::Files, QDir::Name)) {
            const auto path = file.canonicalFilePath();
            if (!QLibrary::isLibrary(path) || paths.contains(path))
                continue;
            paths.insert(path);
            auto extension = std::make_unique<Extension>(this, path);
            auto &ext = *extension;
            const auto meta = ext.loader.metaData();
            const auto data = meta.value("MetaData").toObject();
            const auto name = data.value("name").toString().trimmed();
            const auto version = data.value("version").toString();
            ext.id = data.value("id").toString();
            const auto reject = [&](const QString &reason) {
                m_errors.append(file.fileName() + QStringLiteral(" — ") + reason);
            };
            if (meta.value("IID").toString() != ALCOR_PLUGIN_IID || data.value("apiVersion").toInt() != 1) {
                reject(QStringLiteral("无效的插件或 API 版本不兼容"));
                continue;
            }
            if (!identifier.match(ext.id).hasMatch() || name.isEmpty() || version.isEmpty() || ids.contains(ext.id)) {
                reject(QStringLiteral("插件信息不完整或 ID 重复"));
                continue;
            }
            const auto commands = data.value("commands").toArray();
            QSet<QString> localIds;
            for (const auto &value : commands) {
                const auto cmd = value.toObject();
                const auto id = cmd.value("id").toString();
                const auto title = cmd.value("title").toString().trimmed();
                const auto when = cmd.value("when").toString();
                QStringList locations;
                for (const auto &place : cmd.value("locations").toArray()) {
                    if (place != "toolbar.topLeft" && place != "viewer.context") {
                        locations.clear();
                        break;
                    }
                    locations.append(place.toString());
                }
                if (!identifier.match(id).hasMatch() || !id.startsWith(ext.id + '.') || title.isEmpty() ||
                    localIds.contains(id) || commandIds.contains(id) || locations.isEmpty() ||
                    (when != "media.isImage" && when != "media.isVideo" && when != "media.ready"))
                    break;
                localIds.insert(id);
                auto action = new QAction(title, &ext.loader);
                action->setObjectName(id);
                action->setCheckable(cmd.value("checkable").toBool());
                ext.commands.append({action, cmd.value("order").toInt(100), locations, when});
                connect(action, &QAction::triggered, this, [this, &ext, action] { run(ext, action); });
            }
            if (commands.isEmpty() || ext.commands.size() != commands.size()) {
                reject(QStringLiteral("命令 ID、显示位置或可用条件无效"));
                continue;
            }
            ids.insert(ext.id);
            commandIds.unite(localIds);
            ext.digest = fingerprint(path);
            ext.toggle = new QAction(name + "  " + version, this);
            ext.toggle->setObjectName(ext.id);
            ext.toggle->setCheckable(true);
            ext.toggle->setToolTip(QDir::toNativeSeparators(path));
            ext.toggle->setStatusTip(ext.toggle->toolTip());
            connect(ext.toggle, &QAction::toggled, this, [this, &ext](bool on) { enable(ext, on); });
            m_extensions.push_back(std::move(extension));
            if (remember && !ext.digest.isEmpty() && QSettings().value("extensions/" + ext.id).toString() == ext.digest)
                ext.toggle->setChecked(true);
        }
    }
    refresh();
}

void PluginManager::enable(Extension &extension, bool enabled)
{
    if (!enabled) {
        if (m_capture == &extension)
            release(true);
        ++extension.activation;
        if (auto instance = std::exchange(extension.instance, nullptr))
            instance->deactivate();
        for (const auto &command : std::as_const(extension.commands))
            command.action->setChecked(false);
    }
    if (m_remember) {
        QSettings settings;
        if (enabled)
            settings.setValue("extensions/" + extension.id, extension.digest);
        else
            settings.remove("extensions/" + extension.id);
    }
    refresh();
    emit repaintRequested({});
}

void PluginManager::run(Extension &extension, QAction *action)
{
    if (!extension.toggle->isChecked() || !action->isVisible() || !action->isEnabled())
        return;
    if (!extension.instance) {
        QString error;
        if (extension.digest.isEmpty() || fingerprint(extension.loader.fileName()) != extension.digest)
            error = QStringLiteral("插件文件已变化或不存在，请重启后重新启用。");
        else {
            extension.instance = qobject_cast<Alcor::Plugin *>(extension.loader.instance());
            if (!extension.instance)
                error = extension.loader.errorString();
        }
        if (!extension.instance) {
            const auto reason = extension.toggle->text() + QStringLiteral(" 加载失败。") + error;
            m_errors.append(reason);
            extension.toggle->setChecked(false);
            extension.toggle->setEnabled(false);
            extension.toggle->setToolTip(reason);
            emit message(reason);
            return;
        }
        ++extension.activation;
        extension.instance->activate(extension);
    }
    extension.instance->execute(action->objectName(), action->isChecked());
}

void PluginManager::refresh()
{
    for (const auto &ext : m_extensions) {
        for (const auto &cmd : std::as_const(ext->commands)) {
            const bool available = ext->toggle->isChecked() && m_media.ready &&
                (cmd.when == "media.ready" || (cmd.when == "media.isImage" && m_media.isImage()) ||
                 (cmd.when == "media.isVideo" && m_media.kind == Alcor::Kind::Video));
            cmd.action->setVisible(available);
            cmd.action->setEnabled(available);
        }
    }
}

QList<QAction *> PluginManager::switches() const
{
    QList<QAction *> result;
    for (const auto &ext : m_extensions)
        result.append(ext->toggle);
    return result;
}

QList<QAction *> PluginManager::commands(const QString &location) const
{
    QList<Command> matching;
    for (const auto &ext : m_extensions) {
        for (const auto &cmd : std::as_const(ext->commands)) {
            if (cmd.locations.contains(location))
                matching.append(cmd);
        }
    }
    std::stable_sort(matching.begin(), matching.end(), [](const auto &a, const auto &b) { return a.order < b.order; });
    QList<QAction *> result;
    for (const auto &cmd : std::as_const(matching))
        result.append(cmd.action);
    return result;
}

void PluginManager::update(Alcor::Event event, const Alcor::Media &media)
{
    if (m_media.serial != media.serial || !media.ready || media.playing)
        release(true);
    m_media = media;
    if (event != Alcor::Event::View)
        refresh();
    for (const auto &ext : m_extensions) {
        if (ext->instance)
            ext->instance->onEvent(event, media);
    }
}

void PluginManager::paint(QPainter &painter)
{
    for (const auto &ext : m_extensions) {
        if (ext->available()) {
            painter.save();
            ext->instance->paint(painter, m_media);
            painter.restore();
        }
    }
}

std::optional<Qt::CursorShape> PluginManager::cursor(QPointF point) const
{
    for (auto it = m_extensions.rbegin(); it != m_extensions.rend(); ++it) {
        if ((*it)->available()) {
            if (auto shape = (*it)->instance->cursor(point))
                return shape;
        }
    }
    return {};
}

bool PluginManager::press(QPointF point)
{
    for (auto it = m_extensions.rbegin(); it != m_extensions.rend(); ++it) {
        if ((*it)->available() && (*it)->instance->press(point)) {
            m_capture = it->get();
            return true;
        }
    }
    return false;
}

void PluginManager::drag(QPointF point)
{
    if (m_capture)
        m_capture->instance->drag(point);
}

void PluginManager::release(bool cancelled)
{
    if (auto ext = std::exchange(m_capture, nullptr)) {
        ext->instance->release(cancelled);
        emit captureReleased();
    }
}

void PluginManager::shutdown()
{
    m_remember = false;
    for (const auto &ext : m_extensions)
        ext->toggle->setChecked(false);
}
