#pragma once

#include <alcor/plugin.h>

class QDialog;
class QWidget;

// The caller registers any required lifetime tracking before opening the dialog.
QDialog* createPluginFormDialog(const Alcor::FormRequest& request,
                                bool showDefaults,
                                Alcor::FormValidator validate,
                                Alcor::FormCompletion complete,
                                QWidget* parent);
