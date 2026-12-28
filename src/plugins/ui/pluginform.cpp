#include "pluginform.h"

#include <alcor/dialogwidgets.h>

#include <QCheckBox>
#include <QColor>
#include <QColorDialog>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPixmap>
#include <QPointer>
#include <QPushButton>
#include <QScrollArea>
#include <QSet>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpacerItem>
#include <QSpinBox>
#include <QToolButton>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <utility>

#include "ui/controls.h"
#include "ui/dialog.h"

namespace {
struct SettingEditor {
    const Alcor::Setting* definition = nullptr;
    QLineEdit* line = nullptr;
    QComboBox* choice = nullptr;
    QCheckBox* check = nullptr;
    QSpinBox* integer = nullptr;
    QDoubleSpinBox* number = nullptr;
    Controls::Slider* slider = nullptr;
    QToolButton* color = nullptr;
};

QVariant readEditor(const SettingEditor& editor) {
    switch(editor.definition->type) {
        case Alcor::Setting::Type::Boolean:
            return editor.check->isChecked();
        case Alcor::Setting::Type::Integer:
            return editor.integer->value();
        case Alcor::Setting::Type::Number:
            return editor.number->value();
        case Alcor::Setting::Type::Choice:
            return editor.choice->currentData();
        case Alcor::Setting::Type::String:
        case Alcor::Setting::Type::File:
        case Alcor::Setting::Type::Directory:
            return editor.line->text();
        case Alcor::Setting::Type::Color:
            return editor.color->property("color").toString();
        case Alcor::Setting::Type::Group:
            break;
    }
    return {};
}

QIcon colorSwatch(const QColor& color);

void writeEditor(SettingEditor& editor, const QVariant& value) {
    switch(editor.definition->type) {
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
            if(index >= 0) {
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
            if(!color.isValid()) color = QColor("#ffffff");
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

bool validSchema(const Alcor::SettingsSchema& schema) {
    QSet<QString> keys;
    for(const auto& setting : schema) {
        if(setting.type == Alcor::Setting::Type::Group) continue;
        if(setting.key.trimmed().isEmpty() || keys.contains(setting.key)) return false;
        keys.insert(setting.key);
    }
    return true;
}

QIcon colorSwatch(const QColor& color) {
    QPixmap pixmap(18, 18);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(QColor("#888888"), 1));
    painter.setBrush(color);
    painter.drawRoundedRect(QRectF(1, 1, 16, 16), 4, 4);
    return QIcon(pixmap);
}

class FormWidget final : public QWidget {
public:
    FormWidget(const Alcor::Dialog& ui,
               const Alcor::FormRequest& request,
               bool showDefaults,
               Alcor::FormValidator validate,
               Alcor::FormCompletion complete);

    QSize sizeHint() const override {
        return {558, std::min(550, m_contents->sizeHint().height() + 4)};
    }

private:
    void populate(QDialog* dialog, const Alcor::SettingsValues& initialValues);
    void restoreDefaults();
    void submit(QDialog* dialog, const Alcor::FormValidator& validate);

    const Alcor::SettingsSchema m_schema;
    QMap<QString, SettingEditor> m_editors;
    std::optional<Alcor::SettingsValues> m_accepted;
    bool m_finished = false;
    QWidget* m_contents = new QWidget(this);
    QLabel* m_error = new QLabel(this);
};

FormWidget::FormWidget(const Alcor::Dialog& ui,
                       const Alcor::FormRequest& request,
                       bool showDefaults,
                       Alcor::FormValidator validate,
                       Alcor::FormCompletion complete)
    : QWidget(ui.parent), m_schema(request.fields) {
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    auto scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    populate(ui.window, request.initialValues);
    scroll->setWidget(m_contents);
    // setWidget() enables background filling on the content widget. Let the panel show through.
    m_contents->setAutoFillBackground(false);
    scroll->viewport()->setAutoFillBackground(false);
    layout->addWidget(scroll, 1);

    m_error->setObjectName("dialogError");
    m_error->setTextFormat(Qt::PlainText);
    m_error->setWordWrap(true);
    m_error->hide();
    layout->addWidget(m_error);
    if(showDefaults) {
        auto restore = new QPushButton(QCoreApplication::translate("PluginSettings", "Restore Defaults"), ui.parent);
        connect(restore, &QPushButton::clicked, this, &FormWidget::restoreDefaults);
        ui.footer->insertWidget(0, restore);
    }
    connect(ui.acceptButton, &QPushButton::clicked, this, [this, dialog = ui.window, validate = std::move(validate)] {
        submit(dialog, validate);
    });
    connect(ui.window, &QDialog::finished, this, [this, complete = std::move(complete)](int result) mutable {
        m_finished = true;
        if(auto callback = std::exchange(complete, {}))
            callback(result == QDialog::Accepted ? std::move(m_accepted) : std::nullopt);
    });
}

void FormWidget::restoreDefaults() {
    for(auto it = m_editors.begin(); it != m_editors.end(); ++it) writeEditor(it.value(), it->definition->defaultValue);
    m_error->clear();
    m_error->hide();
}

void FormWidget::submit(QDialog* dialog, const Alcor::FormValidator& validate) {
    Alcor::SettingsValues values;
    for(auto it = m_editors.cbegin(); it != m_editors.cend(); ++it) values.insert(it.key(), readEditor(it.value()));
    // Plugin validation can close the form or switch media.
    const QPointer<FormWidget> guard(this);
    const auto problem = validate ? validate(values) : QString{};
    if(!guard || m_finished) return;
    if(!problem.isEmpty()) {
        m_error->setText(problem);
        m_error->show();
        return;
    }
    m_accepted = std::move(values);
    dialog->accept();
}

void FormWidget::populate(QDialog* dialog, const Alcor::SettingsValues& initialValues) {
    auto contents = m_contents;
    auto form = new QGridLayout(contents);
    form->setContentsMargins(0, 2, 0, 4);
    form->setHorizontalSpacing(12);
    form->setVerticalSpacing(8);
    form->setColumnStretch(1, 1);
    int row = 0;
    bool groupStarted = false;
    for(const auto& definition : m_schema) {
        if(definition.type == Alcor::Setting::Type::Group) {
            if(groupStarted) form->addItem(new QSpacerItem(1, 7), row++, 0, 1, -1);
            auto label = new QLabel(definition.label, contents);
            label->setObjectName("dialogGroup");
            label->setTextFormat(Qt::PlainText);
            form->addWidget(label, row++, 0, 1, -1);
            if(!definition.description.isEmpty()) {
                auto description = new QLabel(definition.description, contents);
                description->setObjectName("dialogDescription");
                description->setTextFormat(Qt::PlainText);
                description->setWordWrap(true);
                form->addWidget(description, row++, 0, 1, -1);
            }
            groupStarted = true;
            continue;
        }
        auto current = initialValues.value(definition.key, definition.defaultValue);
        if(definition.type == Alcor::Setting::Type::Color) {
            QColor color(current.toString());
            if(!color.isValid()) color = QColor("#ffffff");
            current = color.name(QColor::HexArgb);
        }
        SettingEditor editor;
        editor.definition = &definition;

        auto label = new QLabel(definition.label, contents);
        label->setTextFormat(Qt::PlainText);
        label->setWordWrap(true);
        form->addWidget(label, row, 0, Qt::AlignVCenter);

        QWidget* field = nullptr;
        switch(definition.type) {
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
                if(definition.slider) {
                    editor.slider = new Controls::Slider(contents);
                    const int step = std::max(1, editor.integer->singleStep());
                    const int minimum = editor.integer->minimum();
                    editor.slider->setRange(minimum, editor.integer->maximum());
                    editor.slider->setSingleStep(step);
                    QObject::connect(editor.slider,
                                     &QSlider::valueChanged,
                                     editor.integer,
                                     [spin = editor.integer, minimum, step](int value) {
                                         spin->setValue(minimum + qRound(double(value - minimum) / step) * step);
                                     });
                    QObject::connect(editor.integer,
                                     qOverload<int>(&QSpinBox::valueChanged),
                                     editor.slider,
                                     [slider = editor.slider](int value) {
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
                if(definition.slider) {
                    const int scale = qRound(std::pow(10., editor.number->decimals()));
                    const int minimum = qRound(editor.number->minimum() * scale);
                    const int step = std::max(1, qRound(editor.number->singleStep() * scale));
                    editor.slider = new Controls::Slider(contents);
                    editor.slider->setRange(minimum, qRound(editor.number->maximum() * scale));
                    editor.slider->setSingleStep(step);
                    QObject::connect(editor.slider,
                                     &QSlider::valueChanged,
                                     editor.number,
                                     [number = editor.number, minimum, step, scale](int value) {
                                         const int snapped = minimum + qRound(double(value - minimum) / step) * step;
                                         number->setValue(double(snapped) / scale);
                                     });
                    QObject::connect(editor.number,
                                     qOverload<double>(&QDoubleSpinBox::valueChanged),
                                     editor.slider,
                                     [slider = editor.slider, scale](double value) {
                                         const QSignalBlocker blocker(slider);
                                         slider->setValue(qRound(value * scale));
                                     });
                }
                field = editor.number;
                break;
            }
            case Alcor::Setting::Type::Choice:
                editor.choice = new Alcor::DialogChoice(contents);
                for(const auto& option : definition.options) editor.choice->addItem(option.label, option.value);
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
                browse->setObjectName("dialogBrowse");
                browse->setText(QCoreApplication::translate("PluginSettings", "Browse…"));
                browse->setCursor(Qt::PointingHandCursor);
                layout->addWidget(editor.line, 1);
                layout->addWidget(browse);
                const auto type = definition.type;
                const auto title = definition.label;
                const auto filter = definition.fileFilter;
                QObject::connect(browse, &QToolButton::clicked, dialog, [dialog, line = editor.line, type, title, filter] {
                    auto picker = new QFileDialog(dialog, title, line->text(), filter);
                    picker->setAttribute(Qt::WA_DeleteOnClose);
                    picker->setFileMode(type == Alcor::Setting::Type::Directory ? QFileDialog::Directory
                                                                                : QFileDialog::ExistingFile);
                    QObject::connect(picker, &QFileDialog::fileSelected, line, &QLineEdit::setText);
                    picker->open();
                });
                field = holder;
                break;
            }
            case Alcor::Setting::Type::Color:
                editor.color = new QToolButton(contents);
                editor.color->setObjectName("dialogColor");
                editor.color->setCursor(Qt::PointingHandCursor);
                QObject::connect(editor.color, &QToolButton::clicked, dialog, [dialog, button = editor.color] {
                    auto picker = new QColorDialog(QColor(button->property("color").toString()), dialog);
                    picker->setAttribute(Qt::WA_DeleteOnClose);
                    picker->setOption(QColorDialog::DontUseNativeDialog);
                    picker->setWindowTitle(QCoreApplication::translate("PluginSettings", "Choose Color"));
                    QObject::connect(picker, &QColorDialog::colorSelected, button, [button](const QColor& color) {
                        button->setProperty("color", color.name(QColor::HexArgb));
                        button->setText(color.name(QColor::HexRgb));
                        button->setIcon(colorSwatch(color));
                    });
                    picker->open();
                });
                field = editor.color;
                break;
            case Alcor::Setting::Type::Group:
                break;
        }
        auto input = editor.line ? static_cast<QWidget*>(editor.line) : field;
        label->setBuddy(input);
        input->setAccessibleName(definition.label);
        input->setProperty("formField", definition.key);
        if(editor.line) editor.line->setPlaceholderText(definition.placeholder);
        if(editor.slider) {
            form->addWidget(editor.slider, row, 1);
            form->addWidget(field, row, 2);
        } else {
            form->addWidget(field, row, 1, 1, -1);
        }
        ++row;
        if(!definition.description.isEmpty()) {
            auto description = new QLabel(definition.description, contents);
            description->setObjectName("dialogDescription");
            description->setTextFormat(Qt::PlainText);
            description->setWordWrap(true);
            form->addWidget(description, row++, 1, 1, -1);
        }
        writeEditor(editor, current);
        m_editors.insert(definition.key, editor);
    }
    form->setRowStretch(row, 1);
}
}  // namespace

QDialog* createPluginFormDialog(const Alcor::FormRequest& request,
                                bool showDefaults,
                                Alcor::FormValidator validate,
                                Alcor::FormCompletion complete,
                                QWidget* parent) {
    if(request.fields.isEmpty() || !validSchema(request.fields)) return nullptr;
    Alcor::DialogOptions options;
    options.title = request.title;
    options.acceptText = request.acceptText.isEmpty() ? QCoreApplication::translate("QPlatformTheme", "OK") : request.acceptText;
    return createDialog(parent, options, [&](const Alcor::Dialog& ui) {
        return new FormWidget(ui, request, showDefaults, std::move(validate), std::move(complete));
    });
}
