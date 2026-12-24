#pragma once

#include <QPainter>
#include <QPolygonF>
#include <QTransform>
#include <compare>
#include <optional>

namespace Ocr {

struct Label {
    QString text;
    qreal offset;
};

struct TextLine {
    static std::optional<TextLine> fromLabels(const QPolygonF& corners, const QList<Label>& labels);
    qsizetype caret(qreal x) const;
    qsizetype length() const {
        return edges.size() - 1;
    }

    // Both mouse input and painting use the same rectified line coordinates.
    QTransform toLocal;
    QTransform toImage;
    QRectF bounds;
    QString text;
    QList<qsizetype> indices;
    QList<qreal> edges;
    QString separator;
};

class TextLayout {
   public:
    TextLayout() = default;
    explicit TextLayout(QList<TextLine> lines);
    bool empty() const {
        return m_lines.isEmpty();
    }
    bool hit(QPointF point) const;
    bool selectedAt(QPointF point) const;
    bool hasSelection() const {
        return m_anchor != m_focus;
    }
    void clearSelection();
    bool press(QPointF point);
    bool drag(QPointF point);
    bool selectLine(QPointF point);
    void selectAll();
    QString selectedText() const;
    QString allText() const;
    void paint(QPainter& painter) const;

   private:
    struct Position {
        qsizetype line = 0;
        qsizetype index = 0;
        auto operator<=>(const Position&) const = default;
    };
    std::optional<Position> locate(QPointF point, bool nearest) const;
    Position end() const;
    QString text(Position first, Position last) const;
    std::pair<qsizetype, qsizetype> range(qsizetype line) const;
    QList<TextLine> m_lines;
    Position m_anchor, m_focus;
};

}  // namespace Ocr

Q_DECLARE_METATYPE(Ocr::TextLayout)
