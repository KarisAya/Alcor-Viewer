#include "pluginsettings.h"
#include "controls.h"
#include "plugins/pluginmanager.h"

#include <QCheckBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QToolButton>
#include <QWidgetAction>

namespace {
class PluginSwitch final : public QCheckBox {
public:
    using QCheckBox::QCheckBox;
    bool hitButton(const QPoint &pos) const override { return rect().contains(pos); }
};
}

void addPluginSwitch(QMenu *menu, PluginManager &plugins, QAction *toggle, QWidget *parent)
{
    auto row = new QWidget;
    auto layout = new QHBoxLayout(row);
    layout->setContentsMargins(6, 1, 4, 1);
    layout->setSpacing(2);
    auto check = new PluginSwitch(toggle->text(), row);
    check->setMinimumHeight(32);
    check->setChecked(toggle->isChecked());
    check->setToolTip(toggle->toolTip());
    check->setStyleSheet(QStringLiteral(R"(
        QCheckBox { color: #f5f5f5; padding: 0 10px; spacing: 10px; border-radius: 5px; font-size: 13px; }
        QCheckBox:hover, QCheckBox:focus { background: #414141; }
        QCheckBox:disabled { color: #aaa; }
        QCheckBox::indicator { width: 10px; height: 10px; border-radius: 5px; background: #555; }
        QCheckBox::indicator:checked { background: #77bdf2; }
    )"));
    layout->addWidget(check, 1);
    QObject::connect(check, &QCheckBox::clicked, toggle, &QAction::setChecked);
    QObject::connect(toggle, &QAction::toggled, check, &QCheckBox::setChecked);
    if (plugins.configurable(toggle)) {
        auto gear = new QToolButton(row);
        gear->setIcon(Controls::icon(Controls::Symbol::Settings));
        gear->setIconSize({17, 17});
        gear->setFixedSize(30, 30);
        gear->setToolTip(QCoreApplication::translate("PluginSettings", "%1 Settings").arg(toggle->text()));
        gear->setAccessibleName(gear->toolTip());
        layout->addWidget(gear);
        QObject::connect(gear, &QToolButton::clicked, menu, [menu, &plugins, toggle, parent] {
            menu->close();
            plugins.configure(toggle, parent);
        });
    }
    static_cast<QWidgetAction *>(toggle)->setDefaultWidget(row);
    menu->addAction(toggle);
}

void editPluginSettings(Alcor::Plugin &plugin, Alcor::PluginContext &context, const QString &name, QWidget *parent)
{
    QDialog dialog(parent);
    dialog.setWindowTitle(QCoreApplication::translate("PluginSettings", "%1 Settings").arg(name));
    auto editor = plugin.createSettingsWidget(context, &dialog);
    if (!editor) {
        QMessageBox::warning(parent, name, QCoreApplication::translate("PluginSettings", "Could not open plugin settings."));
        return;
    }
    auto layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(20, 18, 20, 16);
    layout->setSpacing(20);
    layout->addWidget(editor);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::RestoreDefaults | QDialogButtonBox::Cancel |
                                        QDialogButtonBox::Ok, &dialog);
    layout->addWidget(buttons);
    QObject::connect(buttons->button(QDialogButtonBox::RestoreDefaults), &QPushButton::clicked,
                     &dialog, [&] { plugin.restoreDefaults(editor); });
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        const auto error = plugin.applySettings(context, editor);
        if (error.isEmpty())
            dialog.accept();
        else
            QMessageBox::warning(&dialog, name, error);
    });
    dialog.exec();
}
