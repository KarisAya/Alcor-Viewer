#include "pluginmanager.h"
#include "ui/controls.h"
#include "ui/pluginform.h"
#include "ui/pluginsettings.h"

#include <QCryptographicHash>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLibrary>
#include <QMenu>
#include <QPluginLoader>
#include <QPointer>
#include <QScopedValueRollback>
#include <QSet>
#include <QSettings>
#include <QSignalBlocker>
#include <QWidgetAction>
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

template <typename Resolve>
QList<QAction *> populateMenu(QMenu &parent, const QList<Alcor::MenuItem> &items, const Resolve &resolve)
{
    QList<QAction *> actions;
    for (const auto &item : items) {
        if (item.type == Alcor::MenuItem::Type::Submenu) {
            if (item.title.trimmed().isEmpty())
                continue;
            auto submenu = new QMenu(item.title, &parent);
            submenu->setObjectName(item.id);
            submenu->addActions(populateMenu(*submenu, item.children, resolve));
            if (submenu->isEmpty()) {
                delete submenu;
                continue;
            }
            Controls::styleMenu(submenu);
            actions.append(submenu->menuAction());
            continue;
        }
        if (item.id.trimmed().isEmpty())
            continue;
        if (auto action = resolve(item, parent))
            actions.append(action);
    }
    return actions;
}
} // namespace

struct PluginManager::Extension final : Alcor::Host {
    explicit Extension(PluginManager *manager, const QString &file) : owner(manager), loader(file) {}
    PluginManager *owner;
    QPluginLoader loader;
    QString id;
    QString digest;
    QAction *toggle = nullptr;
    Alcor::Plugin *instance = nullptr;
    bool active = false;
    bool configurable = false;
    bool closingForms = false;
    QPointer<QDialog> settingsDialog;
    QList<CommandAction> commands;
    QList<Alcor::MenuItem> contextMenu;
    QSet<Alcor::MediaMode> modes;
    quint64 activation = 0;
    struct FormSession {
        QPointer<QDialog> dialog;
        std::optional<quint64> mediaSerial;
        Alcor::FormValidator validate;
        Alcor::FormCompletion complete;
    };
    QHash<quint64, FormSession> forms;

    bool available() const
    {
        const auto &mode = owner->m_media.mode;
        return active && mode && modes.contains(*mode);
    }

    QAction *visibleCommand(const QString &id) const
    {
        const auto it = std::find_if(commands.cbegin(), commands.cend(), [&id](const auto &entry) {
            return entry.command.id == id;
        });
        return it != commands.cend() && it->action->isVisible() ? it->action : nullptr;
    }

    QString key(const QString &name) const { return "plugins/" + id + '/' + name; }
    QString pluginDirectory() const override { return QFileInfo(loader.fileName()).absolutePath(); }
    QVariant setting(const QString &name, const QVariant &fallback) const override
    {
        return QSettings().value(key("settings/" + name), fallback);
    }
    void setSetting(const QString &name, const QVariant &value) override
    {
        QSettings().setValue(key("settings/" + name), value);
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
    quint64 openForm(const Alcor::FormRequest &request,
                     Alcor::FormValidator validate, Alcor::FormCompletion complete) override
    {
        return owner->openForm(*this, request, std::move(validate), std::move(complete));
    }
    void closeForm(quint64 id) override { owner->cancelForm(*this, id); }
};

PluginManager::PluginManager(QString uiLanguage, QObject *parent)
    : QObject(parent), m_uiLanguage(std::move(uiLanguage)) {}
PluginManager::~PluginManager()
{
    shutdown();
}

void PluginManager::setFormParent(QWidget *parent)
{
    m_formParent = parent;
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
            ext.configurable = manifest->settings;
            ext.modes = manifest->modes;
            ext.contextMenu = manifest->contextMenu;
            ids.insert(ext.id);
            for (const auto &cmd : commands) {
                commandIds.insert(cmd.id);
                auto action = new QAction(Controls::icon(cmd.icon), cmd.title, &ext.loader);
                action->setIconVisibleInMenu(true);
                action->setObjectName(cmd.id);
                action->setCheckable(cmd.checkable);
                const auto index = ext.commands.size();
                ext.commands.append({cmd, action});
                connect(action, &QAction::triggered, this, [this, &ext, index] { run(ext, index); });
            }
            ext.digest = fingerprint(path);
            ext.toggle = new QWidgetAction(this);
            ext.toggle->setText(manifest->name);
            ext.toggle->setObjectName(ext.id);
            ext.toggle->setCheckable(true);
            ext.toggle->setToolTip(QDir::toNativeSeparators(path));
            ext.toggle->setStatusTip(ext.toggle->toolTip());
            connect(ext.toggle, &QAction::toggled, this, [this, &ext](bool on) { enable(ext, on, m_remember); });
            m_extensions.push_back(std::move(extension));
            if (!remember || QSettings().value(ext.key("enabled"), true).toBool())
                enable(ext, true, false);
        }
    }
    refresh();
}

bool PluginManager::load(Extension &extension)
{
    if (extension.instance)
        return true;
    QString error;
    if (extension.digest.isEmpty() || fingerprint(extension.loader.fileName()) != extension.digest) {
        error = tr("The plugin file has changed or is missing. Restart the viewer and enable the plugin again.");
    } else {
        extension.instance = qobject_cast<Alcor::Plugin *>(extension.loader.instance());
        if (extension.instance)
            return true;
        error = extension.loader.errorString();
    }
    const auto reason = tr("Could not load %1. %2").arg(extension.toggle->text(), error);
    m_errors.append(reason);
    extension.toggle->setEnabled(false);
    extension.toggle->setToolTip(reason);
    emit message(reason);
    return false;
}

void PluginManager::enable(Extension &extension, bool enabled, bool persist)
{
    if (enabled && !load(extension)) {
        // A load failure never changes the user's preference.
        enabled = false;
        persist = false;
    }
    if (extension.toggle->isChecked() != enabled) {
        const QSignalBlocker blocker(extension.toggle);
        extension.toggle->setChecked(enabled);
    }
    if (persist)
        QSettings().setValue(extension.key("enabled"), enabled);

    if (extension.active == enabled)
        return;
    ++extension.activation;
    extension.active = enabled;
    if (enabled) {
        extension.instance->activate(extension);
        if (extension.available())
            extension.instance->onEvent(Alcor::Event::Ready, m_media);
    } else {
        cancelForms(extension, false);
        if (m_capture == &extension)
            release(true);
        extension.instance->deactivate();
        for (const auto &command : std::as_const(extension.commands))
            command.action->setChecked(false);
    }
    refresh();
    emit repaintRequested({});
}

bool PluginManager::configurable(const QAction *toggle) const
{
    return std::any_of(m_extensions.begin(), m_extensions.end(), [toggle](const auto &ext) {
        return ext->toggle == toggle && ext->configurable;
    });
}

void PluginManager::configure(QAction *toggle, QWidget *parent)
{
    for (const auto &ext : m_extensions) {
        if (ext->toggle == toggle && ext->configurable && load(*ext)) {
            if (ext->settingsDialog) {
                ext->settingsDialog->raise();
                return;
            }
            if (auto dialog = createPluginSettingsDialog(*ext->instance, *ext, toggle->text(), parent)) {
                ext->settingsDialog = dialog;
                connect(dialog, &QDialog::finished, &ext->loader,
                        [extension = ext.get()] { extension->settingsDialog.clear(); });
                dialog->open();
            }
            return;
        }
    }
}

quint64 PluginManager::openForm(Extension &extension, const Alcor::FormRequest &request,
                                Alcor::FormValidator validate, Alcor::FormCompletion complete)
{
    if (!extension.active || (request.mediaBound && !extension.available()) ||
        extension.closingForms || !m_formParent)
        return 0;

    do {
        ++m_nextFormId;
    } while (!m_nextFormId || extension.forms.contains(m_nextFormId));

    const auto id = m_nextFormId;
    auto *dialog = createPluginFormDialog(
        request, false,
        [&extension, id](const Alcor::SettingsValues &values) {
            const auto it = extension.forms.constFind(id);
            const auto validate = it == extension.forms.cend() ? Alcor::FormValidator{} : it->validate;
            return validate ? validate(values) : QString{};
        },
        [this, &extension, id](std::optional<Alcor::SettingsValues> values) {
            finishForm(extension, id, std::move(values));
        },
        m_formParent);
    if (!dialog)
        return 0;

    extension.forms.insert(id, {dialog, request.mediaBound ? std::optional{m_media.serial} : std::nullopt,
                                std::move(validate), std::move(complete)});
    connect(dialog, &QObject::destroyed, &extension.loader, [this, &extension, id] {
        finishForm(extension, id, std::nullopt);
    });
    dialog->open();
    return id;
}

void PluginManager::finishForm(Extension &extension, quint64 id, std::optional<Alcor::SettingsValues> values)
{
    auto session = extension.forms.take(id);
    if (session.mediaSerial && session.mediaSerial != m_media.serial)
        values.reset();
    if (extension.active && session.complete)
        session.complete(std::move(values));
}

void PluginManager::cancelForm(Extension &extension, quint64 id, bool notifyPlugin)
{
    const auto session = extension.forms.take(id);
    if (session.dialog)
        session.dialog->reject();
    if (notifyPlugin && extension.active && session.complete)
        session.complete(std::nullopt);
}

void PluginManager::cancelForms(Extension &extension, bool mediaBoundOnly)
{
    const QScopedValueRollback closing(extension.closingForms, true);
    const auto ids = extension.forms.keys();
    for (const auto id : ids) {
        const auto it = extension.forms.constFind(id);
        if (it != extension.forms.cend() && (!mediaBoundOnly || it->mediaSerial))
            cancelForm(extension, id, mediaBoundOnly);
    }
}

void PluginManager::run(Extension &extension, qsizetype index)
{
    const auto &[command, action] = extension.commands.at(index);
    if (extension.available() && command.matches(m_media))
        extension.instance->execute(command.id, action->isChecked());
}

void PluginManager::refresh()
{
    for (const auto &ext : m_extensions) {
        for (const auto &[command, action] : std::as_const(ext->commands)) {
            const bool available = ext->active && command.matches(m_media);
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

QList<QAction *> PluginManager::contextCommands(QMenu &parent) const
{
    QList<QAction *> actions;
    QSet<QAction *> placed;
    for (const auto &ext : m_extensions) {
        actions.append(populateMenu(parent, ext->contextMenu, [&ext, &placed](const Alcor::MenuItem &item, QMenu &) {
            auto action = ext->visibleCommand(item.id);
            if (action)
                placed.insert(action);
            return action;
        }));
    }
    for (auto action : commands(Plugins::Location::ContextMenu)) {
        if (action->isVisible() && !placed.contains(action))
            actions.append(action);
    }
    return actions;
}

void PluginManager::update(Alcor::Event event, const Alcor::Media &media)
{
    const bool modeChanged = m_media.mode != media.mode;
    const bool mediaChanged = m_media.serial != media.serial || modeChanged || !media.ready();
    if (m_media.serial != media.serial || modeChanged || !media.ready() || (!m_media.playing && media.playing))
        release(true);
    m_media = media;
    if (mediaChanged) {
        for (const auto &ext : m_extensions)
            cancelForms(*ext, true);
    }
    if (modeChanged)
        refresh();
    for (const auto &ext : m_extensions) {
        // Even an unavailable extension must be able to cancel work for the old file.
        if (ext->active && (event == Alcor::Event::Changed || ext->available()))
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

Qt::CursorShape PluginManager::dragCursor() const
{
    return m_capture ? m_capture->instance->dragCursor() : Qt::ArrowCursor;
}

bool PluginManager::doubleClick(QPointF point)
{
    for (auto it = m_extensions.rbegin(); it != m_extensions.rend(); ++it) {
        if ((*it)->available() && (*it)->instance->doubleClick(point))
            return true;
    }
    return false;
}

bool PluginManager::standardAction(Alcor::StandardAction action)
{
    for (auto it = m_extensions.rbegin(); it != m_extensions.rend(); ++it) {
        if ((*it)->available() && (*it)->instance->standardAction(action))
            return true;
    }
    return false;
}

QList<QAction *> PluginManager::contextMenu(std::optional<QPointF> point, QMenu &parent)
{
    for (auto it = m_extensions.rbegin(); it != m_extensions.rend(); ++it) {
        auto &ext = **it;
        if (!ext.available())
            continue;
        const auto items = ext.instance->contextMenu(point);
        const auto actions = populateMenu(parent, items, [this, &ext](const Alcor::MenuItem &item, QMenu &menu) {
            if (item.title.trimmed().isEmpty())
                return ext.visibleCommand(item.id);
            auto action = new QAction(item.title, &menu);
            action->setObjectName(item.id);
            connect(action, &QAction::triggered, this,
                    [this, &ext, id = item.id, generation = ext.activation, serial = m_media.serial] {
                if (ext.available() && generation == ext.activation && serial == m_media.serial)
                    ext.instance->execute(id, false);
            });
            return action;
        });
        if (!actions.isEmpty())
            return actions;
    }
    return {};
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
    for (const auto &ext : m_extensions) {
        if (ext->settingsDialog)
            ext->settingsDialog->reject();
        enable(*ext, false, false);
    }
}
