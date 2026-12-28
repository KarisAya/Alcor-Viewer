#pragma once

// Optional Qt Widgets helpers for custom dialog content.
#include "lineicon.h"
#include <QComboBox>
#include <QPolygonF>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QStyleOptionComboBox>
#include <QVariant>

namespace Alcor {
class DialogChoice final : public QComboBox {
public:
    explicit DialogChoice(QWidget *parent) : QComboBox(parent)
    {
        setProperty("dialogChoice", true);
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
    const QIcon m_arrow = lineIcon([](QPainter &painter) {
        painter.drawPolyline(QPolygonF{{5, 9}, {12, 16}, {19, 9}});
    });
};

} // namespace Alcor
