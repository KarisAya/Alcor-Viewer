#pragma once

#include "media.h"
#include <QIcon>
#include <QList>
#include <QSet>
#include <functional>
#include <utility>

namespace Alcor {

// Local IDs start with an ASCII letter and use letters, digits, '_' or '-'.
// The host prefixes them with the plugin ID. One command can have several placements.
struct CommandId {
    QString value;
};

struct MenuItem {
    enum class Type { Command, Submenu };

    Type type;
    QString id;
    QString title;
    QList<MenuItem> children;

    MenuItem(CommandId command) : type(Type::Command), id(std::move(command.value)) {}

    static MenuItem submenu(QString id, QString title, QList<MenuItem> children)
    {
        return MenuItem(std::move(id), std::move(title), std::move(children));
    }

private:
    MenuItem(QString id, QString title, QList<MenuItem> children)
        : type(Type::Submenu), id(std::move(id)), title(std::move(title)), children(std::move(children)) {}
};

struct PluginRegistry {
    using Modes = QSet<MediaMode>;
    struct Command {
        QString id;
        QString title;
        QIcon icon;
        Modes modes;
        bool checkable;
        std::function<void(bool)> trigger;
    };
    struct Tool {
        QString id;
        int order;
    };

    // Set the plugin's supported modes even if it only handles events. A command
    // inherits these modes unless it explicitly selects a subset.
    Modes modes;
    QList<Command> commands;
    QList<Tool> toolbar;
    // Appended to the default menu. Commands used only in overrideContextMenu()
    // need no placement here. Their callbacks have the same activation lifetime.
    QList<MenuItem> contextMenu;

    CommandId command(QString id, QString title, std::function<void()> run, QIcon icon = {}, Modes subset = {})
    {
        std::function<void(bool)> trigger;
        if (run)
            trigger = [run = std::move(run)](bool) { run(); };
        commands.append({id, std::move(title), std::move(icon), std::move(subset), false, std::move(trigger)});
        return {std::move(id)};
    }

    CommandId toggle(QString id, QString title, std::function<void(bool)> run, QIcon icon = {}, Modes subset = {})
    {
        commands.append({id, std::move(title), std::move(icon), std::move(subset), true, std::move(run)});
        return {std::move(id)};
    }

    void addToToolbar(CommandId command, int order = 100)
    {
        toolbar.append({std::move(command.value), order});
    }
};

} // namespace Alcor
