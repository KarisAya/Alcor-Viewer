#include "manifest.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QRegularExpression>
#include <utility>

namespace Plugins
{
namespace
{
using Mode = Alcor::MediaMode;
const QHash<QString, Mode> modeNames = {
    {"still", Mode::StillImage}, {"animation", Mode::Animation}, {"video", Mode::Video}};
const QHash<QString, Location> locationNames = {{"toolbar.topLeft", Location::Toolbar},
                                                {"viewer.context", Location::ContextMenu}};

template <typename T> QSet<T> parseSet(const QJsonValue &value, const QHash<QString, T> &names)
{
    QSet<T> result;
    for (const auto &entry : value.toArray()) {
        const auto it = names.constFind(entry.toString());
        if (it == names.cend() || result.contains(it.value()))
            return {};
        result.insert(it.value());
    }
    return result;
}
} // namespace

std::optional<Manifest> Manifest::parse(const QJsonObject &data, const QString &uiLanguage, QString &error)
{
    static const QRegularExpression identifier(R"(^[a-zA-Z][a-zA-Z0-9_-]*(\.[a-zA-Z0-9_-]+)+$)");
    error.clear();
    Manifest manifest;
    manifest.id = data.value("id").toString();
    manifest.name = data.value("name").toString().trimmed();
    const auto commands = data.value("commands").toArray();
    if (!identifier.match(manifest.id).hasMatch() || manifest.name.isEmpty() ||
        data.value("version").toString().trimmed().isEmpty()) {
        error = QCoreApplication::translate("PluginManifest", "Invalid plugin id, name, or version.");
        return {};
    }
    manifest.settings = data.value("settings").toBool();
    manifest.modes = parseSet(data.value("modes"), modeNames);
    if ((data.contains("modes") && manifest.modes.isEmpty()) ||
        (data.contains("settings") && !data.value("settings").isBool()) ||
        (data.contains("commands") && !data.value("commands").isArray()) ||
        (commands.isEmpty() && manifest.modes.isEmpty())) {
        error = QCoreApplication::translate("PluginManifest", "Invalid plugin modes, settings or commands.");
        return {};
    }
    // Metadata is available before the plugin is enabled or its code is loaded.
    const auto translation = uiLanguage == "en" ? QJsonObject{}
                                                : data.value("translations").toObject().value(uiLanguage).toObject();
    const auto name = translation.value("name").toString().trimmed();
    if (!name.isEmpty())
        manifest.name = name;
    const auto titles = translation.value("commands").toObject();
    QSet<QString> ids;
    for (const auto &entry : commands) {
        const auto object = entry.toObject();
        Command command;
        command.id = object.value("id").toString();
        command.title = object.value("title").toString().trimmed();
        command.modes = object.contains("modes") ? parseSet(object.value("modes"), modeNames) : manifest.modes;
        command.locations = parseSet(object.value("locations"), locationNames);
        if (!identifier.match(command.id).hasMatch() || !command.id.startsWith(manifest.id + '.') ||
            ids.contains(command.id))
            error = QCoreApplication::translate("PluginManifest", "Command %1 has an invalid or duplicate id.")
                        .arg(ids.size() + 1);
        else if (command.title.isEmpty())
            error = QCoreApplication::translate("PluginManifest", "Command %1 is missing its title.").arg(command.id);
        else if (command.modes.isEmpty() || (!manifest.modes.isEmpty() && !manifest.modes.contains(command.modes)))
            error = QCoreApplication::translate(
                        "PluginManifest", "Invalid modes for command %1. Use still, animation, or video without duplicates.")
                        .arg(command.id);
        else if (command.locations.isEmpty())
            error = QCoreApplication::translate("PluginManifest", "Invalid locations for command %1.").arg(command.id);
        if (!error.isEmpty())
            return {};
        const auto title = titles.value(command.id).toString().trimmed();
        if (!title.isEmpty())
            command.title = title;
        command.icon = object.value("icon").toString();
        command.checkable = object.value("checkable").toBool();
        command.order = object.value("order").toInt(100);
        ids.insert(command.id);
        manifest.commands.append(std::move(command));
    }
    if (manifest.modes.isEmpty()) {
        for (const auto &command : std::as_const(manifest.commands))
            manifest.modes.unite(command.modes);
    }
    return manifest;
}
} // namespace Plugins
