#include "pluginsettings.h"

#include "controls.h"
#include "plugins/pluginmanager.h"

#include <QCheckBox>
#include <QColor>
#include <QColorDialog>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QScrollArea>
#include <QSet>
#include <QShowEvent>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpacerItem>
#include <QSpinBox>
#include <QStyle>
#include <QStyleOptionComboBox>
#include <QStyledItemDelegate>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWidgetAction>
#include <algorithm>
#include <cmath>

namespace {
class PluginSwitch final : public QCheckBox {
public:
    using QCheckBox::QCheckBox;
    bool hitButton(const QPoint &pos) const override { return rect().contains(pos); }
};

class SettingsChoice final : public QComboBox {
public:
    explicit SettingsChoice(QWidget *parent) : QComboBox(parent)
    {
        setObjectName("settingsChoice");
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        setItemDelegate(new QStyledItemDelegate(this));
        connect(this, &QComboBox::currentTextChanged, this, &QWidget::setToolTip);
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        QComboBox::paintEvent(event);
        QStyleOptionComboBox option;
        initStyleOption(&option);
        const auto area = style()->subControlRect(QStyle::CC_ComboBox, &option, QStyle::SC_ComboBoxArrow, this);
        QPainter painter(this);
        const auto arrow = QStyle::alignedRect(layoutDirection(), Qt::AlignCenter, QSize(16, 16), area);
        m_arrow.paint(&painter, arrow, Qt::AlignCenter, isEnabled() ? QIcon::Normal : QIcon::Disabled);
    }

private:
    const QIcon m_arrow = Controls::icon(Controls::Symbol::Down);
};

class SettingsDialog final : public QDialog {
public:
    explicit SettingsDialog(QWidget *parent) : QDialog(parent, Qt::Dialog | Qt::FramelessWindowHint)
    {
        setModal(true);
        setWindowModality(Qt::WindowModal);
        setAttribute(Qt::WA_TranslucentBackground);
        setAttribute(Qt::WA_NoSystemBackground);
        setObjectName("pluginSettingsOverlay");
        setStyleSheet(QStringLiteral(R"(
            #pluginSettingsOverlay { background: transparent; color: #f2f2f2; }
            #settingsPanel, #settingsScroll { background: #2c2c2c; }
            #settingsPanel { border: 1px solid #4b4b4b; border-radius: 12px; }
            #settingsTitle { color: #f5f5f5; font-size: 17px; font-weight: 600; }
            #settingsGroup { color: #bde2ff; font-size: 13px; font-weight: 600; }
            #settingsLabel { color: #ededed; font-size: 13px; }
            #settingsDescription { color: #b8b8b8; font-size: 12px; }
            #settingsError { color: #ffad91; font-size: 12px; }
            QLineEdit, QSpinBox, QDoubleSpinBox, QComboBox {
                color: #f3f3f3; background: #202020; border: 1px solid #505050;
                border-radius: 5px; min-height: 30px; padding: 0 8px;
                selection-color: #fff; selection-background-color: #47769a;
            }
            QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus, QComboBox:focus {
                border-color: #77bdf2;
            }
            #settingsChoice { padding-right: 30px; }
            #settingsChoice::drop-down { subcontrol-origin: padding; border: none; width: 30px; }
            #settingsChoice::down-arrow { image: none; width: 0; height: 0; }
            #settingsChoice QAbstractItemView {
                color: #f3f3f3; background: #2c2c2c; border: 1px solid #505050;
                selection-color: #f5f5f5; selection-background-color: #364e62;
                outline: none;
            }
            #settingsChoice QAbstractItemView::item { padding: 6px 8px; }
            #settingsChoice QAbstractItemView::item:hover { background: #414141; }
            #settingsChoice QAbstractItemView::item:selected { background: #364e62; }
            QCheckBox { color: #ededed; spacing: 8px; }
            QCheckBox::indicator { width: 16px; height: 16px; border: 1px solid #777;
                                   border-radius: 4px; background: #202020; }
            QCheckBox::indicator:checked { border-color: #77bdf2; background: #77bdf2; }
            #settingsScroll { border: none; }
            #settingsViewport, #settingsContents { background: transparent; }
            #settingsScroll QScrollBar:vertical { background: transparent; width: 14px; margin: 0; }
            #settingsScroll QScrollBar::handle:vertical {
                background: #626262; border-radius: 4px; min-height: 24px; margin-left: 6px;
            }
            #settingsScroll QScrollBar::handle:vertical:hover { background: #858585; }
            #settingsScroll QScrollBar::add-line:vertical, #settingsScroll QScrollBar::sub-line:vertical { height: 0; }
            #settingsScroll QScrollBar::add-page:vertical, #settingsScroll QScrollBar::sub-page:vertical {
                background: transparent;
            }
            QToolButton#settingsBrowse, QToolButton#settingsColor {
                color: #f2f2f2; background: #393939; border: 1px solid #555;
                border-radius: 5px; min-height: 30px; padding: 0 9px;
            }
            QToolButton#settingsBrowse:hover, QToolButton#settingsColor:hover { background: #484848; }
            QPushButton {
                color: #f2f2f2; background: #393939; border: 1px solid #555;
                border-radius: 6px; min-height: 34px; padding: 0 14px;
            }
            QPushButton:hover { background: #484848; }
            QPushButton:focus { border-color: #77bdf2; }
            QPushButton#settingsAccept { color: #101820; background: #83caff; border-color: #83caff; }
            QPushButton#settingsAccept:hover { background: #9fd6ff; }
        )"));
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.fillRect(rect(), QColor(0, 0, 0, 158));
    }

    void showEvent(QShowEvent *event) override
    {
        QDialog::showEvent(event);
        if (auto owner = parentWidget()) {
            const auto origin = owner->mapToGlobal(QPoint(0, 0));
            setGeometry(QRect(origin, owner->size()));
        }
    }
};

struct SettingEditor {
    const Alcor::Setting *definition = nullptr;
    QLineEdit *line = nullptr;
    QComboBox *choice = nullptr;
    QCheckBox *check = nullptr;
    QSpinBox *integer = nullptr;
    QDoubleSpinBox *number = nullptr;
    Controls::Slider *slider = nullptr;
    QToolButton *color = nullptr;
};

QVariant readEditor(const SettingEditor &editor)
{
    switch (editor.definition->type) {
    case Alcor::Setting::Type::Boolean: return editor.check->isChecked();
    case Alcor::Setting::Type::Integer: return editor.integer->value();
    case Alcor::Setting::Type::Number: return editor.number->value();
    case Alcor::Setting::Type::Choice: return editor.choice->currentData();
    case Alcor::Setting::Type::String:
    case Alcor::Setting::Type::File:
    case Alcor::Setting::Type::Directory: return editor.line->text();
    case Alcor::Setting::Type::Color: return editor.color->property("color").toString();
    case Alcor::Setting::Type::Group: break;
    }
    return {};
}

QIcon colorSwatch(const QColor &color);

void writeEditor(SettingEditor &editor, const QVariant &value)
{
    switch (editor.definition->type) {
    case Alcor::Setting::Type::Boolean:
        editor.check->setChecked(value.toBool());
        break;
    case Alcor::Setting::Type::Integer: {
        const auto number = value.toInt();
        editor.integer->setValue(number);
        break;
    }
    case Alcor::Setting::Type::Number: {
        const auto number = value.toDouble();
        editor.number->setValue(number);
        break;
    }
    case Alcor::Setting::Type::Choice: {
        const int index = editor.choice->findData(value);
        if (index >= 0) {
            editor.choice->setCurrentIndex(index);
        } else {
            const auto missing = QCoreApplication::translate("PluginSettings", "Unavailable: %1").arg(value.toString());
            editor.choice->addItem(missing, value);
            editor.choice->setCurrentIndex(editor.choice->count() - 1);
        }
        break;
    }
    case Alcor::Setting::Type::String:
    case Alcor::Setting::Type::File:
    case Alcor::Setting::Type::Directory:
        editor.line->setText(value.toString());
        break;
    case Alcor::Setting::Type::Color: {
        QColor color(value.toString());
        if (!color.isValid())
            color = QColor("#ffffff");
        editor.color->setProperty("color", color.name(QColor::HexArgb));
        editor.color->setText(color.name(QColor::HexRgb));
        editor.color->setIcon(colorSwatch(color));
        editor.color->setIconSize({18, 18});
        break;
    }
    case Alcor::Setting::Type::Group:
        break;
    }
}

bool validSchema(const Alcor::SettingsSchema &schema)
{
    QSet<QString> keys;
    for (const auto &setting : schema) {
        if (setting.type == Alcor::Setting::Type::Group)
            continue;
        if (setting.key.trimmed().isEmpty() || keys.contains(setting.key))
            return false;
        keys.insert(setting.key);
    }
    return true;
}

QIcon colorSwatch(const QColor &color)
{
    QPixmap pixmap(18, 18);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(QColor("#888888"), 1));
    painter.setBrush(color);
    painter.drawRoundedRect(QRectF(1, 1, 16, 16), 4, 4);
    return QIcon(pixmap);
}
} // namespace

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
    const auto schema = plugin.settings(context);
    if (schema.isEmpty() || !validSchema(schema))
        return;

    SettingsDialog dialog(parent);
    dialog.setWindowTitle(QCoreApplication::translate("PluginSettings", "%1 Settings").arg(name));
    auto root = new QVBoxLayout(&dialog);
    root->setContentsMargins(18, 18, 18, 18);
    root->addStretch(1);

    auto panel = new QFrame(&dialog);
    panel->setObjectName("settingsPanel");
    panel->setMinimumWidth(360);
    panel->setMaximumWidth(600);
    auto panelLayout = new QVBoxLayout(panel);
    panelLayout->setContentsMargins(20, 16, 20, 18);
    panelLayout->setSpacing(14);

    auto heading = new QHBoxLayout;
    auto title = new QLabel(QCoreApplication::translate("PluginSettings", "%1 Settings").arg(name), panel);
    title->setObjectName("settingsTitle");
    title->setTextFormat(Qt::PlainText);
    heading->addWidget(title, 1);
    auto close = new QToolButton(panel);
    close->setIcon(Controls::icon(Controls::Symbol::Close));
    close->setIconSize({16, 16});
    close->setFixedSize(30, 30);
    close->setToolTip(QCoreApplication::translate("PluginSettings", "Close"));
    close->setAccessibleName(close->toolTip());
    heading->addWidget(close);
    panelLayout->addLayout(heading);

    auto scroll = new QScrollArea(panel);
    scroll->setObjectName("settingsScroll");
    scroll->viewport()->setObjectName("settingsViewport");
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto contents = new QWidget(scroll);
    contents->setObjectName("settingsContents");
    auto form = new QGridLayout(contents);
    form->setContentsMargins(0, 2, 0, 4);
    form->setHorizontalSpacing(12);
    form->setVerticalSpacing(8);
    form->setColumnStretch(1, 1);
    QMap<QString, SettingEditor> editors;
    Alcor::SettingsValues initial;
    Alcor::SettingsValues defaults;
    int row = 0;
    bool groupStarted = false;
    for (const auto &definition : schema) {
        if (definition.type == Alcor::Setting::Type::Group) {
            if (groupStarted)
                form->addItem(new QSpacerItem(1, 7), row++, 0, 1, -1);
            auto label = new QLabel(definition.label, contents);
            label->setObjectName("settingsGroup");
            label->setTextFormat(Qt::PlainText);
            form->addWidget(label, row++, 0, 1, -1);
            if (!definition.description.isEmpty()) {
                auto description = new QLabel(definition.description, contents);
                description->setObjectName("settingsDescription");
                description->setTextFormat(Qt::PlainText);
                description->setWordWrap(true);
                form->addWidget(description, row++, 0, 1, -1);
            }
            groupStarted = true;
            continue;
        }
        auto current = context.setting(definition.key, definition.defaultValue);
        if (definition.type == Alcor::Setting::Type::Color) {
            QColor color(current.toString());
            if (!color.isValid())
                color = QColor("#ffffff");
            current = color.name(QColor::HexArgb);
        }
        initial.insert(definition.key, current);
        defaults.insert(definition.key, definition.defaultValue);
        SettingEditor editor;
        editor.definition = &definition;

        auto label = new QLabel(definition.label, contents);
        label->setObjectName("settingsLabel");
        label->setTextFormat(Qt::PlainText);
        label->setWordWrap(true);
        form->addWidget(label, row, 0, Qt::AlignVCenter);

        QWidget *field = nullptr;
        switch (definition.type) {
        case Alcor::Setting::Type::Boolean:
            editor.check = new QCheckBox(contents);
            field = editor.check;
            break;
        case Alcor::Setting::Type::Integer: {
            editor.integer = new QSpinBox(contents);
            editor.integer->setRange(definition.minimum.isValid() ? definition.minimum.toInt() : -999999999,
                                     definition.maximum.isValid() ? definition.maximum.toInt() : 999999999);
            editor.integer->setSingleStep(definition.step.isValid() ? definition.step.toInt() : 1);
            editor.integer->setSuffix(definition.suffix);
            if (definition.slider) {
                editor.slider = new Controls::Slider(contents);
                const int step = std::max(1, editor.integer->singleStep());
                const int minimum = editor.integer->minimum();
                editor.slider->setRange(minimum, editor.integer->maximum());
                editor.slider->setSingleStep(step);
                QObject::connect(editor.slider, &QSlider::valueChanged, editor.integer,
                                 [spin = editor.integer, minimum, step](int value) {
                    spin->setValue(minimum + qRound(double(value - minimum) / step) * step);
                });
                QObject::connect(editor.integer, qOverload<int>(&QSpinBox::valueChanged),
                                 editor.slider, [slider = editor.slider](int value) {
                    const QSignalBlocker blocker(slider);
                    slider->setValue(value);
                });
            }
            field = editor.integer;
            break;
        }
        case Alcor::Setting::Type::Number: {
            editor.number = new QDoubleSpinBox(contents);
            editor.number->setRange(definition.minimum.isValid() ? definition.minimum.toDouble() : -1e9,
                                    definition.maximum.isValid() ? definition.maximum.toDouble() : 1e9);
            editor.number->setSingleStep(definition.step.isValid() ? definition.step.toDouble() : 0.1);
            editor.number->setDecimals(std::clamp(definition.decimals, 0, 8));
            editor.number->setSuffix(definition.suffix);
            if (definition.slider) {
                const int scale = qRound(std::pow(10., editor.number->decimals()));
                const int minimum = qRound(editor.number->minimum() * scale);
                const int step = std::max(1, qRound(editor.number->singleStep() * scale));
                editor.slider = new Controls::Slider(contents);
                editor.slider->setRange(minimum, qRound(editor.number->maximum() * scale));
                editor.slider->setSingleStep(step);
                QObject::connect(editor.slider, &QSlider::valueChanged, editor.number,
                                 [number = editor.number, minimum, step, scale](int value) {
                    const int snapped = minimum + qRound(double(value - minimum) / step) * step;
                    number->setValue(double(snapped) / scale);
                });
                QObject::connect(editor.number, qOverload<double>(&QDoubleSpinBox::valueChanged),
                                 editor.slider, [slider = editor.slider, scale](double value) {
                    const QSignalBlocker blocker(slider);
                    slider->setValue(qRound(value * scale));
                });
            }
            field = editor.number;
            break;
        }
        case Alcor::Setting::Type::Choice:
            editor.choice = new SettingsChoice(contents);
            for (const auto &option : definition.options)
                editor.choice->addItem(option.label, option.value);
            field = editor.choice;
            break;
        case Alcor::Setting::Type::String:
            editor.line = new QLineEdit(contents);
            field = editor.line;
            break;
        case Alcor::Setting::Type::File:
        case Alcor::Setting::Type::Directory: {
            auto holder = new QWidget(contents);
            auto layout = new QHBoxLayout(holder);
            layout->setContentsMargins(0, 0, 0, 0);
            layout->setSpacing(8);
            editor.line = new QLineEdit(holder);
            auto browse = new QToolButton(holder);
            browse->setObjectName("settingsBrowse");
            browse->setText(QCoreApplication::translate("PluginSettings", "Browse…"));
            browse->setCursor(Qt::PointingHandCursor);
            layout->addWidget(editor.line, 1);
            layout->addWidget(browse);
            const auto type = definition.type;
            const auto title = definition.label;
            const auto filter = definition.fileFilter;
            QObject::connect(browse, &QToolButton::clicked, &dialog,
                             [&dialog, line = editor.line, type, title, filter] {
                const auto path = type == Alcor::Setting::Type::Directory
                    ? QFileDialog::getExistingDirectory(&dialog, title, line->text())
                    : QFileDialog::getOpenFileName(&dialog, title, line->text(), filter);
                if (!path.isEmpty())
                    line->setText(path);
            });
            field = holder;
            break;
        }
        case Alcor::Setting::Type::Color:
            editor.color = new QToolButton(contents);
            editor.color->setObjectName("settingsColor");
            editor.color->setCursor(Qt::PointingHandCursor);
            QObject::connect(editor.color, &QToolButton::clicked, &dialog,
                             [&dialog, button = editor.color] {
                QColorDialog picker(QColor(button->property("color").toString()), &dialog);
                picker.setOption(QColorDialog::DontUseNativeDialog);
                picker.setWindowTitle(QCoreApplication::translate("PluginSettings", "Choose Color"));
                if (picker.exec() == QDialog::Accepted) {
                    const auto color = picker.selectedColor();
                    button->setProperty("color", color.name(QColor::HexArgb));
                    button->setText(color.name(QColor::HexRgb));
                    button->setIcon(colorSwatch(color));
                }
            });
            field = editor.color;
            break;
        case Alcor::Setting::Type::Group:
            break;
        }
        if (editor.slider) {
            form->addWidget(editor.slider, row, 1);
            form->addWidget(field, row, 2);
        } else {
            form->addWidget(field, row, 1, 1, -1);
        }
        ++row;
        if (!definition.description.isEmpty()) {
            auto description = new QLabel(definition.description, contents);
            description->setObjectName("settingsDescription");
            description->setTextFormat(Qt::PlainText);
            description->setWordWrap(true);
            form->addWidget(description, row++, 1, 1, -1);
        }
        writeEditor(editor, current);
        editors.insert(definition.key, editor);
    }
    form->setRowStretch(row, 1);
    scroll->setWidget(contents);
    // setWidget() enables background filling on the content widget. Let the panel show through.
    contents->setAutoFillBackground(false);
    scroll->viewport()->setAutoFillBackground(false);
    panelLayout->addWidget(scroll, 1);

    auto error = new QLabel(panel);
    error->setObjectName("settingsError");
    error->setWordWrap(true);
    error->hide();
    panelLayout->addWidget(error);
    auto footer = new QHBoxLayout;
    auto restore = new QPushButton(QCoreApplication::translate("PluginSettings", "Restore Defaults"), panel);
    auto cancel = new QPushButton(QCoreApplication::translate("PluginSettings", "Cancel"), panel);
    auto accept = new QPushButton(QCoreApplication::translate("PluginSettings", "Save"), panel);
    accept->setObjectName("settingsAccept");
    accept->setDefault(true);
    footer->addWidget(restore);
    footer->addStretch(1);
    footer->addWidget(cancel);
    footer->addWidget(accept);
    panelLayout->addLayout(footer);

    auto center = new QVBoxLayout;
    center->addStretch(1);
    center->addWidget(panel, 0, Qt::AlignHCenter);
    center->addStretch(1);
    root->addLayout(center, 5);
    root->addStretch(1);

    QObject::connect(close, &QToolButton::clicked, &dialog, &QDialog::reject);
    QObject::connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
    QObject::connect(restore, &QPushButton::clicked, &dialog, [&] {
        for (auto it = editors.begin(); it != editors.end(); ++it)
            writeEditor(it.value(), defaults.value(it.key()));
        error->clear();
        error->hide();
    });
    QObject::connect(accept, &QPushButton::clicked, &dialog, [&] {
        Alcor::SettingsValues values;
        for (auto it = editors.cbegin(); it != editors.cend(); ++it)
            values.insert(it.key(), readEditor(it.value()));
        const auto problem = plugin.validateSettings(context, values);
        if (!problem.isEmpty()) {
            error->setText(problem);
            error->show();
            return;
        }
        for (auto it = values.cbegin(); it != values.cend(); ++it) {
            if (initial.value(it.key()) != it.value())
                context.setSetting(it.key(), it.value());
        }
        plugin.settingsChanged(context, values);
        dialog.accept();
    });

    const int width = std::clamp(parent->width() - 40, 360, 600);
    const int height = std::clamp(parent->height() - 40, 260, 680);
    panel->setFixedWidth(width);
    panel->setMaximumHeight(height);
    dialog.resize(parent->size());
    dialog.exec();
}
