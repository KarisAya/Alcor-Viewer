#include "manifest.h"

#include <QJsonArray>
#include <QRegularExpression>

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

std::optional<Manifest> Manifest::parse(const QJsonObject &data, QString &error)
{
    static const QRegularExpression identifier(R"(^[a-zA-Z][a-zA-Z0-9_-]*(\.[a-zA-Z0-9_-]+)+$)");
    error.clear();
    Manifest manifest;
    manifest.id = data.value("id").toString();
    manifest.name = data.value("name").toString().trimmed();
    const auto commands = data.value("commands").toArray();
    if (!identifier.match(manifest.id).hasMatch() || manifest.name.isEmpty() ||
        data.value("version").toString().trimmed().isEmpty()) {
        error = QStringLiteral("插件 id、name 或 version 无效。");
        return {};
    }
    if (commands.isEmpty()) {
        error = QStringLiteral("插件缺少 commands 列表。");
        return {};
    }
    QSet<QString> ids;
    for (const auto &entry : commands) {
        const auto object = entry.toObject();
        Command command;
        command.id = object.value("id").toString();
        command.title = object.value("title").toString().trimmed();
        command.modes = parseSet(object.value("modes"), modeNames);
        command.locations = parseSet(object.value("locations"), locationNames);
        if (!identifier.match(command.id).hasMatch() || !command.id.startsWith(manifest.id + '.') ||
            ids.contains(command.id))
            error = QStringLiteral("第 %1 条命令的 id 无效或重复。").arg(ids.size() + 1);
        else if (command.title.isEmpty())
            error = QStringLiteral("命令 %1 缺少 title。").arg(command.id);
        else if (command.modes.isEmpty())
            error = QStringLiteral("命令 %1 的 modes 无效，应列出不重复的 still、animation 或 video。").arg(command.id);
        else if (command.locations.isEmpty())
            error = QStringLiteral("命令 %1 的 locations 无效。").arg(command.id);
        if (!error.isEmpty())
            return {};
        command.icon = object.value("icon").toString();
        command.checkable = object.value("checkable").toBool();
        command.order = object.value("order").toInt(100);
        ids.insert(command.id);
        manifest.commands.append(std::move(command));
    }
    return manifest;
}
} // namespace Plugins
