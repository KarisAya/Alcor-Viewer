#pragma once

#include <QRectF>
#include <QSize>
#include <QTransform>

class Viewport {
public:
    enum class Mode { Fit, Original, Manual };
    void resize(QSize viewport, qreal dpr);
    void reset(QSize media);
    void fit();
    void original(QPointF anchor);
    void zoom(qreal factor, QPointF anchor);
    void pan(QPointF delta);
    Mode mode() const {
        return m_mode;
    }
    qreal ratio() const {
        return m_ratio;
    }
    qreal scale() const {
        return m_ratio / m_dpr;
    }
    QSize media() const {
        return m_media;
    }
    QRectF rect() const {
        return {m_offset, QSizeF(m_media) * scale()};
    }
    QPointF center() const {
        return QPointF(m_size.width(), m_size.height()) * 0.5;
    }
    QPointF toMedia(QPointF point) const {
        return (point - m_offset) / scale();
    }
    QTransform transform() const {
        return QTransform(scale(), 0, 0, scale(), m_offset.x(), m_offset.y());
    }
    bool canPan() const {
        return rect().width() > m_size.width() || rect().height() > m_size.height();
    }

private:
    qreal fitRatio() const;
    void limit();
    QSize m_size{1, 1};
    QSize m_media;
    Mode m_mode = Mode::Fit;
    qreal m_dpr = 1;
    qreal m_ratio = 1;
    QPointF m_offset;
};
