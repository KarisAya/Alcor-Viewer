#pragma once

#include <alcor/plugin.h>

class QAction;
class QDialog;
class QMenu;
class PluginManager;
class QWidget;

void addPluginSwitch(QMenu *menu, PluginManager &plugins, QAction *toggle, QWidget *parent);
QDialog *createPluginSettingsDialog(Alcor::Plugin &plugin, Alcor::PluginContext &context,
                                    const QString &name, QWidget *parent);
