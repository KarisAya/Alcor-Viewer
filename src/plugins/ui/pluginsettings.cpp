#include "pluginsettings.h"

#include "pluginform.h"
#include "plugins/pluginmanager.h"
#include "ui/controls.h"

#include <QCheckBox>
#include <QColor>
#include <QCoreApplication>
#include <QHBoxLayout>
#include <QMenu>
#include <QToolButton>
#include <QWidgetAction>

namespace {
class PluginSwitch final : public QCheckBox {
public:
    using QCheckBox::QCheckBox;
    bool hitButton(const QPoint &pos) const override { return rect().contains(pos); }
};

} // namespace

void addPluginSwitch(QMenu *menu, PluginManager &plugins, QAction *toggle, QWidget *parent)
{
    auto row = new QWidget;
    auto layout = new QHBoxLayout(row);
    layout->setContentsMargins(6, 1, 4, 1);
    layout->setSpacing(2);
    auto check = new PluginSwitch(toggle->text(), row);
    check->setMinimumHeight(32);
    const auto sync = [toggle, check] {
        check->setChecked(toggle->isChecked());
        check->setEnabled(toggle->isEnabled());
        check->setToolTip(toggle->toolTip());
    };
    sync();
    check->setStyleSheet(QStringLiteral(R"(
        QCheckBox { color: #f5f5f5; padding: 0 10px; spacing: 10px; border-radius: 5px; font-size: 13px; }
        QCheckBox:hover, QCheckBox:focus { background: #414141; }
        QCheckBox:disabled { color: #aaa; }
        QCheckBox::indicator { width: 10px; height: 10px; border-radius: 5px; background: #555; }
        QCheckBox::indicator:checked { background: #77bdf2; }
    )"));
    layout->addWidget(check, 1);
    QObject::connect(check, &QCheckBox::clicked, toggle, &QAction::setChecked);
    QObject::connect(toggle, &QAction::changed, check, sync);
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

QDialog *createPluginSettingsDialog(Alcor::Plugin &plugin, Alcor::PluginContext &context,
                                    const QString &name, QWidget *parent)
{
    Alcor::FormRequest request;
    request.fields = plugin.settings(context);
    request.title = QCoreApplication::translate("PluginSettings", "%1 Settings").arg(name);
    request.acceptText = QCoreApplication::translate("PluginSettings", "Save");
    for (const auto &definition : std::as_const(request.fields)) {
        if (definition.type == Alcor::Setting::Type::Group)
            continue;
        auto value = context.setting(definition.key, definition.defaultValue);
        if (definition.type == Alcor::Setting::Type::Color) {
            QColor color(value.toString());
            if (!color.isValid())
                color = QColor("#ffffff");
            value = color.name(QColor::HexArgb);
        }
        request.initialValues.insert(definition.key, value);
    }

    return createPluginFormDialog(
        request, true,
        [&plugin, &context](const Alcor::SettingsValues &values) {
            return plugin.validateSettings(context, values);
        },
        [&plugin, &context, initial = request.initialValues](std::optional<Alcor::SettingsValues> values) {
            if (!values)
                return;
            for (auto it = values->cbegin(); it != values->cend(); ++it) {
                if (initial.value(it.key()) != it.value())
                    context.setSetting(it.key(), it.value());
            }
            plugin.settingsChanged(context, *values);
        },
        parent);
}
