#include "textlayout.h"

#include <QTextBoundaryFinder>
#include <algorithm>
#include <cmath>
#include <limits>

namespace Ocr {
namespace {

const QRectF unit(0, 0, 1, 1);

struct Fragment {
    QRectF box;
    qsizetype index;
};

// Look for a whitespace gutter that persists across the entire block.
qsizetype splitAtGap(QList<Fragment> &block, bool columns, qreal minimum)
{
    const auto start = [columns](const Fragment &f) { return columns ? f.box.left() : f.box.top(); };
    const auto end = [columns](const Fragment &f) { return columns ? f.box.right() : f.box.bottom(); };
    std::stable_sort(block.begin(), block.end(), [&](const auto &a, const auto &b) { return start(a) < start(b); });
    qreal edge = end(block.first());
    qsizetype split = 0;
    for (qsizetype i = 1; i < block.size(); ++i) {
        const auto gap = start(block.at(i)) - edge;
        if (gap > minimum) {
            minimum = gap;
            split = i;
        }
        edge = std::max(edge, end(block.at(i)));
    }
    return split;
}

void orderBlock(QList<Fragment> block, qreal height, const QList<TextLine> &lines, QList<TextLine> &out, int depth)
{
    // Preserve columns when possible. A heading across both columns may require
    // separating paragraphs horizontally first.
    if (depth < 12 && block.size() > 2) {
        auto split = splitAtGap(block, true, 1.6 * height);
        if (!split || split == 1 || split == block.size() - 1)
            split = splitAtGap(block, false, 0.6 * height);
        if (split) {
            orderBlock(block.first(split), height, lines, out, depth + 1);
            orderBlock(block.sliced(split), height, lines, out, depth + 1);
            return;
        }
    }
    std::stable_sort(block.begin(), block.end(), [](const auto &a, const auto &b) {
        return a.box.center().y() < b.box.center().y();
    });
    for (qsizetype i = 0; i < block.size();) {
        const auto row = block.at(i).box;
        qsizetype j = i + 1;
        while (j < block.size() && block.at(j).box.center().y() <= row.center().y() + row.height() * 0.48)
            ++j;
        std::stable_sort(block.begin() + i, block.begin() + j,
                         [](const auto &a, const auto &b) { return a.box.left() < b.box.left(); });
        for (auto k = i; k < j; ++k) {
            out.append(lines.at(block.at(k).index));
            if (k == i)
                out.last().separator = "\n";
            else if (block.at(k).box.left() - block.at(k - 1).box.right() > row.height() * 0.12)
                out.last().separator = " ";
        }
        i = j;
    }
}

} // namespace

std::optional<TextLine> TextLine::fromLabels(const QPolygonF &corners, const QList<Label> &labels)
{
    TextLine line;
    if (labels.isEmpty() || !QTransform::squareToQuad(corners, line.toImage))
        return {};
    bool ok;
    line.toLocal = line.toImage.inverted(&ok);
    if (!ok)
        return {};
    line.bounds = corners.boundingRect();

    // A dictionary entry may span several graphemes. Conversely a combining
    // mark may be a separate entry. Interpolate within each entry first, then
    // keep only actual grapheme boundaries in the concatenated UTF-16 string.
    QList<qreal> positions{0};
    if (labels.size() > 1)
        positions[0] = std::max(0., labels[0].offset - (labels[1].offset - labels[0].offset) * .5);
    for (qsizetype i = 0; i < labels.size(); ++i) {
        const auto &label = labels.at(i);
        if (label.text.isEmpty() || !(label.offset >= 0 && label.offset <= 1) ||
            (i && label.offset <= labels.at(i - 1).offset))
            return {};
        const auto left = positions.last();
        const auto right = i + 1 < labels.size() ? (label.offset + labels.at(i + 1).offset) / 2.
                         : i ? std::min(1., label.offset + (label.offset - labels.at(i - 1).offset) * .5) : 1.;
        for (qsizetype k = 1; k <= label.text.size(); ++k)
            positions.append(left + (right - left) * k / label.text.size());
        line.text += label.text;
    }
    QTextBoundaryFinder finder(QTextBoundaryFinder::Grapheme, line.text);
    for (qsizetype i = 0; i >= 0; i = finder.toNextBoundary()) {
        line.indices.append(i);
        line.edges.append(positions.at(i));
    }
    if (line.length() < 1)
        return {};
    return line;
}

qsizetype TextLine::caret(qreal x) const
{
    const auto right = std::lower_bound(edges.cbegin(), edges.cend(), x) - edges.cbegin();
    if (right == 0 || right > length())
        return right == 0 ? 0 : length();
    return x - edges.at(right - 1) < edges.at(right) - x ? right - 1 : right;
}

TextLayout::TextLayout(QList<TextLine> lines)
{
    if (lines.isEmpty())
        return;
    // Deskew only the reading-order calculation. Keep every individual
    // quadrilateral, including perspective and mixed angles, for interaction.
    QPointF axis;
    for (const auto &line : std::as_const(lines))
        axis += line.toImage.map(QPointF(1, .5)) - line.toImage.map(QPointF(0, .5));
    QTransform deskew;
    deskew.rotateRadians(-std::atan2(axis.y(), axis.x()));
    QList<Fragment> fragments;
    QList<qreal> heights;
    for (qsizetype i = 0; i < lines.size(); ++i) {
        const auto box = (lines.at(i).toImage * deskew).map(QPolygonF(unit)).boundingRect();
        fragments.append({box, i});
        heights.append(box.height());
    }
    const auto median = heights.begin() + heights.size() / 2;
    std::nth_element(heights.begin(), median, heights.end());
    orderBlock(fragments, *median, lines, m_lines, 0);
}

std::optional<TextLayout::Position> TextLayout::locate(QPointF point, bool nearest) const
{
    qreal best = std::numeric_limits<qreal>::infinity();
    std::optional<Position> position;
    for (qsizetype i = 0; i < m_lines.size(); ++i) {
        const auto &line = m_lines.at(i);
        if (!nearest && !line.bounds.contains(point))
            continue;
        const auto p = line.toLocal.map(point);
        if (!std::isfinite(p.x()) || !std::isfinite(p.y()))
            continue;
        qreal distance;
        if (unit.contains(p)) {
            // Prefer the closest baseline when neighboring boxes overlap.
            distance = std::abs(p.y() - .5) - 1;
        } else if (nearest) {
            // Clamp to the nearest point on the line while dragging in a gap.
            const auto q = line.toImage.map(QPointF(std::clamp(p.x(), 0., 1.), std::clamp(p.y(), 0., 1.)));
            distance = QPointF::dotProduct(q - point, q - point);
        } else {
            continue;
        }
        if (distance < best) {
            best = distance;
            position = Position{i, line.caret(p.x())};
        }
    }
    return position;
}

bool TextLayout::hit(QPointF point) const
{
    return locate(point, false).has_value();
}

void TextLayout::clearSelection()
{
    m_anchor = m_focus = {};
}

bool TextLayout::press(QPointF point)
{
    const auto position = locate(point, false);
    m_anchor = m_focus = position.value_or(Position{});
    return position.has_value();
}

bool TextLayout::drag(QPointF point)
{
    const auto position = locate(point, true);
    if (!position || *position == m_focus)
        return false;
    m_focus = *position;
    return true;
}

bool TextLayout::selectLine(QPointF point)
{
    const auto position = locate(point, false);
    if (!position)
        return false;
    m_anchor = {position->line, 0};
    m_focus = {position->line, m_lines.at(position->line).length()};
    return true;
}

TextLayout::Position TextLayout::end() const
{
    return empty() ? Position{} : Position{m_lines.size() - 1, m_lines.last().length()};
}

void TextLayout::selectAll()
{
    m_anchor = {};
    m_focus = end();
}

std::pair<qsizetype, qsizetype> TextLayout::range(qsizetype line) const
{
    const auto [first, last] = std::minmax(m_anchor, m_focus);
    return {first.line == line ? first.index : 0, last.line == line ? last.index : m_lines.at(line).length()};
}

bool TextLayout::selectedAt(QPointF point) const
{
    if (!hasSelection())
        return false;
    const auto [first, last] = std::minmax(m_anchor, m_focus);
    for (auto i = first.line; i <= last.line; ++i) {
        const auto &line = m_lines.at(i);
        const auto [a, b] = range(i);
        const auto p = line.toLocal.map(point);
        if (a < b && unit.contains(p) && p.x() >= line.edges.at(a) && p.x() <= line.edges.at(b))
            return true;
    }
    return false;
}

void TextLayout::paint(QPainter &painter) const
{
    if (!hasSelection())
        return;
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(0, 120, 215, 100));
    const auto [first, last] = std::minmax(m_anchor, m_focus);
    for (auto i = first.line; i <= last.line; ++i) {
        const auto &line = m_lines.at(i);
        const auto [a, b] = range(i);
        if (a == b)
            continue;
        const auto left = line.edges.at(a);
        const auto right = line.edges.at(b);
        painter.drawPolygon(line.toImage.map(QPolygonF{{left, 0}, {right, 0}, {right, 1}, {left, 1}}));
    }
}

QString TextLayout::text(Position first, Position last) const
{
    QString result;
    if (first == last)
        return result;
    for (auto i = first.line; i <= last.line; ++i) {
        const auto &line = m_lines.at(i);
        const auto start = i == first.line ? line.indices.at(first.index) : 0;
        const auto stop = i == last.line ? line.indices.at(last.index) : line.text.size();
        if (stop <= start)
            continue;
        if (!result.isEmpty())
            result += line.separator;
        result += QStringView(line.text).mid(start, stop - start);
    }
    return result;
}

QString TextLayout::selectedText() const
{
    return text(std::min(m_anchor, m_focus), std::max(m_anchor, m_focus));
}

QString TextLayout::allText() const
{
    return text({}, end());
}

} // namespace Ocr
