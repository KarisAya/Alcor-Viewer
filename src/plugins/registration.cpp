#include "registration.h"

#include <QCoreApplication>
#include <QRegularExpression>

namespace Plugins
{
QString validateRegistration(const Alcor::PluginRegistry &registry)
{
    using Mode = Alcor::MediaMode;
    static const QSet<Mode> supported{Mode::StillImage, Mode::Animation, Mode::Video};
    static const QRegularExpression localId(R"(\A[a-zA-Z][a-zA-Z0-9_-]*\z)");
    if (registry.modes.isEmpty() || !supported.contains(registry.modes))
        return QCoreApplication::translate("PluginRegistry", "Invalid plugin media modes.");

    QSet<QString> commands;
    for (const auto &command : registry.commands) {
        if (!localId.match(command.id).hasMatch() || commands.contains(command.id) ||
            command.title.trimmed().isEmpty() || !command.trigger || !registry.modes.contains(command.modes))
            return QCoreApplication::translate("PluginRegistry", "Invalid or duplicate command: %1").arg(command.id);
        commands.insert(command.id);
    }
    QSet<QString> tools;
    for (const auto &tool : registry.toolbar) {
        if (!commands.contains(tool.id) || tools.contains(tool.id))
            return QCoreApplication::translate("PluginRegistry", "Invalid or duplicate toolbar command: %1").arg(tool.id);
        tools.insert(tool.id);
    }
    QSet<QString> submenus;
    const auto validMenu = [&](auto &&self, const QList<Alcor::MenuItem> &items) -> bool {
        for (const auto &item : items) {
            if (item.type == Alcor::MenuItem::Type::Command) {
                if (!commands.contains(item.id))
                    return false;
            } else {
                if (!localId.match(item.id).hasMatch() || commands.contains(item.id) || submenus.contains(item.id) ||
                    item.title.trimmed().isEmpty() || item.children.isEmpty())
                    return false;
                submenus.insert(item.id);
                if (!self(self, item.children))
                    return false;
            }
        }
        return true;
    };
    if (!validMenu(validMenu, registry.contextMenu))
        return QCoreApplication::translate("PluginRegistry", "Invalid context menu or command reference.");
    return {};
}
} // namespace Plugins
