#pragma once

#include <QIcon>
#include <QIconEngine>
#include <QPainter>
#include <QPixmap>
#include <functional>
#include <utility>

namespace Alcor {
namespace detail {
class LineIcon final : public QIconEngine {
public:
    explicit LineIcon(std::function<void(QPainter&)> draw) : m_draw(std::move(draw)) {}
    QIconEngine* clone() const override {
        return new LineIcon(m_draw);
    }
    QPixmap scaledPixmap(const QSize& size, QIcon::Mode mode, QIcon::State state, qreal dpr) override {
        return pixmap(size * dpr, mode, state);
    }
    QPixmap pixmap(const QSize& size, QIcon::Mode mode, QIcon::State state) override {
        QPixmap result(size);
        result.fill(Qt::transparent);
        QPainter p(&result);
        paint(&p, result.rect(), mode, state);
        return result;
    }
    void paint(QPainter* p, const QRect& rect, QIcon::Mode mode, QIcon::State) override {
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        p->translate(rect.topLeft());
        p->scale(rect.width() / 24., rect.height() / 24.);
        const QColor ink = mode == QIcon::Disabled ? QColor(132, 132, 132) : QColor(241, 241, 241);
        p->setPen(QPen(ink, 1.65, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p->setBrush(Qt::NoBrush);
        m_draw(*p);
        p->restore();
    }

private:
    std::function<void(QPainter&)> m_draw;
};
}  // namespace detail

// Optional helper for a scalable, monochrome QIcon. Draw in a 24 x 24 viewport.
inline QIcon lineIcon(std::function<void(QPainter&)> draw) {
    return QIcon(new detail::LineIcon(std::move(draw)));
}
}  // namespace Alcor
