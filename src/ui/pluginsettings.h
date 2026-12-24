#pragma once

#include <alcor/plugin.h>

class QAction;
class QMenu;
class PluginManager;

void addPluginSwitch(QMenu *menu, PluginManager &plugins, QAction *toggle, QWidget *parent);
void editPluginSettings(Alcor::Plugin &plugin, Alcor::PluginContext &context, const QString &name, QWidget *parent);
