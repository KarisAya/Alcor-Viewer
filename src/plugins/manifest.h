#pragma once

#include <alcor/plugin.h>
#include <QJsonObject>
#include <QSet>

namespace Plugins
{

enum class Location { Toolbar, ContextMenu };

struct Command {
    QString id;
    QString title;
    QString icon;
    int order = 100;
    bool checkable = false;
    QSet<Location> locations;
    QSet<Alcor::MediaMode> modes;

    bool matches(const Alcor::Media &media) const { return media.mode && modes.contains(*media.mode); }
};

struct Manifest {
    QString id;
    QString name;
    QSet<Alcor::MediaMode> modes;
    bool settings = false;
    QList<Command> commands;
    QList<Alcor::MenuItem> contextMenu;
    static std::optional<Manifest> parse(const QJsonObject &data, const QString &uiLanguage, QString &error);
};

} // namespace Plugins
