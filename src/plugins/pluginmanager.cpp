#include "pluginmanager.h"
#include "ui/controls.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLibrary>
#include <QPluginLoader>
#include <QPointer>
#include <QSet>
#include <QSettings>
#include <algorithm>
#include <utility>

namespace
{
QStringList entryNames(const QString &name)
{
#if defined(Q_OS_WIN)
    return {name + ".dll"};
#elif defined(Q_OS_MACOS)
    return {name + ".so", name + ".dylib", "lib" + name + ".so", "lib" + name + ".dylib"};
#else
    return {name + ".so", "lib" + name + ".so"};
#endif
}

QFileInfoList pluginCandidates(const QDir &root)
{
    // Keep single-file plugins first, and never scan a package's dependencies.
    auto candidates = root.entryInfoList(QDir::Files, QDir::Name);
    for (const auto &folder : root.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
        const QDir package(folder.absoluteFilePath());
        for (const auto &name : entryNames(folder.fileName())) {
            const QFileInfo entry(package, name);
            if (entry.isFile()) {
                candidates.append(entry);
                break;
            }
        }
    }
    return candidates;
}

QString fingerprint(const QString &path)
{
    QFile file(path);
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!file.open(QIODevice::ReadOnly) || !hash.addData(&file))
        return {};
    return QString::fromLatin1(hash.result().toHex());
}

struct CommandAction {
    Plugins::Command command;
    QAction *action;
};
} // namespace

struct PluginManager::Extension final : Alcor::Host {
    explicit Extension(PluginManager *manager, const QString &file) : owner(manager), loader(file) {}
    PluginManager *owner;
    QPluginLoader loader;
    QString id;
    QString digest;
    QAction *toggle = nullptr;
    Alcor::Plugin *instance = nullptr;
    QList<CommandAction> commands;
    QSet<Alcor::MediaMode> modes;
    quint64 activation = 0;

    bool available() const
    {
        const auto &mode = owner->m_media.mode;
        return instance && toggle->isChecked() && mode && modes.contains(*mode);
    }

    Alcor::Media media() const override { return owner->m_media; }
    QString uiLanguage() const override { return owner->m_uiLanguage; }
    void invalidate(QRectF rect) override { emit owner->repaintRequested(rect); }
    void notify(const QString &text) override { emit owner->message(text); }
    void requestImage(quint64 tag) override
    {
        if (!owner->m_provider || !available())
            return;
        owner->m_provider([this, guard = QPointer<PluginManager>(owner), tag, generation = activation,
                           serial = owner->m_media.serial](const QImage &image, const QString &error) {
            if (guard && generation == activation && serial == owner->m_media.serial && available())
                instance->imageReady(tag, image, error);
        });
    }
};

PluginManager::PluginManager(QString uiLanguage, QObject *parent)
    : QObject(parent), m_uiLanguage(std::move(uiLanguage)) {}
PluginManager::~PluginManager()
{
    shutdown();
}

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
    for (const auto &directory : directories) {
        const QDir root(directory);
        for (const auto &file : pluginCandidates(root)) {
            const auto path = file.canonicalFilePath();
            if (!QLibrary::isLibrary(path) || paths.contains(path))
                continue;
            paths.insert(path);
            auto extension = std::make_unique<Extension>(this, path);
            auto &ext = *extension;
            const auto meta = ext.loader.metaData();
            const auto reject = [&](const QString &reason) {
                m_errors.append(tr("%1 — %2").arg(root.relativeFilePath(file.absoluteFilePath()), reason));
            };
            if (meta.value("IID").toString() != ALCOR_PLUGIN_IID) {
                reject(tr("Invalid plugin or incompatible API version"));
                continue;
            }
            QString error;
            const auto manifest = Plugins::Manifest::parse(meta.value("MetaData").toObject(), m_uiLanguage, error);
            if (!manifest) {
                reject(error);
                continue;
            }
            const auto &commands = manifest->commands;
            if (ids.contains(manifest->id) || std::any_of(commands.cbegin(), commands.cend(), [&](const auto &command) {
                    return commandIds.contains(command.id);
                })) {
                reject(tr("Duplicate plugin or command ID"));
                continue;
            }
            ext.id = manifest->id;
            ids.insert(ext.id);
            for (const auto &cmd : commands) {
                commandIds.insert(cmd.id);
                auto action = new QAction(Controls::icon(cmd.icon), cmd.title, &ext.loader);
                action->setIconVisibleInMenu(true);
                action->setObjectName(cmd.id);
                action->setCheckable(cmd.checkable);
                const auto index = ext.commands.size();
                ext.commands.append({cmd, action});
                ext.modes.unite(cmd.modes);
                connect(action, &QAction::triggered, this, [this, &ext, index] { run(ext, index); });
            }
            ext.digest = fingerprint(path);
            ext.toggle = new QAction(manifest->name, this);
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

void PluginManager::run(Extension &extension, qsizetype index)
{
    const auto &[command, action] = extension.commands.at(index);
    if (!extension.toggle->isChecked() || !command.matches(m_media))
        return;
    if (!extension.instance) {
        QString error;
        if (extension.digest.isEmpty() || fingerprint(extension.loader.fileName()) != extension.digest)
            error = tr("The plugin file has changed or is missing. Restart the viewer and enable the plugin again.");
        else {
            auto *object = extension.loader.instance();
            extension.instance = qobject_cast<Alcor::Plugin *>(object);
            if (!extension.instance) {
                error = extension.loader.errorString();
            } else if (auto *resources = qobject_cast<Alcor::PluginResources *>(object)) {
                resources->setPluginDirectory(QFileInfo(extension.loader.fileName()).absolutePath());
            }
        }
        if (!extension.instance) {
            const auto reason = tr("Could not load %1. %2").arg(extension.toggle->text(), error);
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
    if (extension.instance && command.matches(m_media))
        extension.instance->execute(command.id, action->isChecked());
}

void PluginManager::refresh()
{
    for (const auto &ext : m_extensions) {
        for (const auto &[command, action] : std::as_const(ext->commands)) {
            const bool available = ext->toggle->isChecked() && command.matches(m_media);
            action->setVisible(available);
            action->setEnabled(available);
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

QList<QAction *> PluginManager::commands(Plugins::Location location) const
{
    QList<const CommandAction *> matching;
    for (const auto &ext : m_extensions) {
        for (const auto &entry : std::as_const(ext->commands)) {
            if (entry.command.locations.contains(location))
                matching.append(&entry);
        }
    }
    std::stable_sort(matching.begin(), matching.end(),
                     [](const auto &a, const auto &b) { return a->command.order < b->command.order; });
    QList<QAction *> result;
    for (const auto cmd : std::as_const(matching))
        result.append(cmd->action);
    return result;
}

void PluginManager::update(Alcor::Event event, const Alcor::Media &media)
{
    const bool modeChanged = m_media.mode != media.mode;
    if (m_media.serial != media.serial || modeChanged || !media.ready() || (!m_media.playing && media.playing))
        release(true);
    m_media = media;
    if (modeChanged)
        refresh();
    for (const auto &ext : m_extensions) {
        // Even an unavailable extension must be able to cancel work for the old file.
        if (ext->instance && (event == Alcor::Event::Changed || ext->available()))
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
