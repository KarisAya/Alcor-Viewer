#pragma once

#include <QVideoFrame>
#include <QWidget>
#include <optional>

#include "viewport.h"

class PluginManager;

class Canvas final : public QWidget {
    Q_OBJECT
public:
    explicit Canvas(PluginManager& plugins, QWidget* parent = nullptr);
    const Viewport& view() const {
        return m_view;
    }
    void clear();
    void setImage(const QImage& pixels, QSize original);
    void setVideo(const QVideoFrame& frame, QSize size);
    void fit();
    void original();
    void zoom(qreal factor);
    void cancelInput();

signals:
    void viewChanged();
    void contextRequested(QPoint globalPos, std::optional<QPointF> mediaPoint);

protected:
    bool event(QEvent* event) override;
    void paintEvent(QPaintEvent*) override;
    void resizeEvent(QResizeEvent*) override;
    void wheelEvent(QWheelEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;

private:
    void changed();
    void hover(QPointF pos);
    bool interactive() const {
        return !m_view.media().isEmpty();
    }
    PluginManager& m_plugins;
    Viewport m_view;
    QImage m_image;
    QVideoFrame m_frame;
    QPointF m_previous;
    Qt::MouseButton m_panButton = Qt::NoButton;
};
