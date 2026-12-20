#include "viewport.h"
#include <algorithm>

void Viewport::resize(QSize viewport, qreal dpr)
{
    const auto focus = toMedia(center());
    m_size = viewport.expandedTo({1, 1});
    m_dpr = dpr;
    if (m_mode == Mode::Fit) {
        fit();
    } else {
        m_offset = center() - focus * scale();
        limit();
    }
}

void Viewport::reset(QSize media)
{
    m_media = media;
    m_mode = Mode::Original;
    m_ratio = 1;
    m_offset = center() - QPointF(media.width(), media.height()) * (scale() / 2);
}

qreal Viewport::fitRatio() const
{
    if (m_media.isEmpty())
        return 1;
    return std::min(m_size.width() * m_dpr / m_media.width(),
                    m_size.height() * m_dpr / m_media.height());
}

void Viewport::fit()
{
    m_mode = Mode::Fit;
    m_ratio = fitRatio();
    m_offset = center() - QPointF(m_media.width(), m_media.height()) * (scale() / 2);
    limit();
}

void Viewport::original(QPointF anchor)
{
    const auto mediaPoint = toMedia(anchor);
    m_mode = Mode::Original;
    m_ratio = 1;
    m_offset = anchor - mediaPoint * scale();
    limit();
}

void Viewport::zoom(qreal factor, QPointF anchor)
{
    const auto mediaPoint = toMedia(anchor);
    m_mode = Mode::Manual;
    const auto minRatio = std::min(0.01, 16.0 / std::max(1, std::max(m_media.width(), m_media.height())));
    // A tiny image can fill the window at more than 64x. Keep the next zoom step continuous.
    const auto fit = fitRatio();
    m_ratio = std::clamp(m_ratio * factor, std::min(minRatio, fit), std::max(64.0, fit));
    m_offset = anchor - mediaPoint * scale();
    limit();
}

void Viewport::pan(QPointF delta)
{
    m_offset += delta;
    limit();
}

void Viewport::limit()
{
    auto bound = [](qreal pos, qreal available, qreal content) {
        return content <= available ? (available - content) / 2 : std::clamp(pos, available - content, 0.0);
    };
    m_offset.setX(bound(m_offset.x(), m_size.width(), m_media.width() * scale()));
    m_offset.setY(bound(m_offset.y(), m_size.height(), m_media.height() * scale()));
}
