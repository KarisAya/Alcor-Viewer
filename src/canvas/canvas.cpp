#include "canvas.h"
#include "plugins/pluginmanager.h"

#include <QContextMenuEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>
#include <cmath>

Canvas::Canvas(PluginManager &plugins, QWidget *parent) : QWidget(parent), m_plugins(plugins)
{
    setObjectName("canvas");
    setAccessibleName(tr("Media canvas"));
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    setAttribute(Qt::WA_OpaquePaintEvent);
    m_view.resize(size(), devicePixelRatioF());
    connect(&plugins, &PluginManager::repaintRequested, this, [this](QRectF rect) {
        if (rect.isEmpty()) {
            update();
            hover(mapFromGlobal(QCursor::pos()));
        } else {
            update(m_view.transform().mapRect(rect).toAlignedRect().adjusted(-2, -2, 2, 2));
        }
    });
    connect(&plugins, &PluginManager::captureReleased, this, &QWidget::unsetCursor);
}

void Canvas::clear()
{
    cancelInput();
    m_view.reset({});
    m_image = {};
    m_frame = {};
    update();
}

void Canvas::setImage(const QImage &pixels, QSize original)
{
    m_frame = {};
    m_image = pixels;
    if (m_view.media() != original) {
        m_view.reset(original);
        changed();
    } else {
        update();
    }
}

void Canvas::setVideo(const QVideoFrame &frame, QSize size)
{
    if (!frame.isValid() || size.isEmpty())
        return;
    m_image = {};
    m_frame = frame;
    if (m_view.media() != size) {
        m_view.reset(size);
        changed();
    } else {
        update();
    }
}

void Canvas::fit()
{
    m_view.fit();
    changed();
}

void Canvas::original()
{
    if (interactive()) {
        m_view.original(m_view.center());
        changed();
    }
}

void Canvas::zoom(qreal factor)
{
    if (interactive()) {
        m_view.zoom(factor, m_view.center());
        changed();
    }
}

void Canvas::changed()
{
    emit viewChanged();
    update();
    hover(mapFromGlobal(QCursor::pos()));
}

void Canvas::cancelInput()
{
    m_panButton = Qt::NoButton;
    m_plugins.release(true);
    unsetCursor();
}

bool Canvas::event(QEvent *event)
{
    if (event->type() == QEvent::DevicePixelRatioChange) {
        m_view.resize(size(), devicePixelRatioF());
        changed();
    } else if (event->type() == QEvent::FocusOut || event->type() == QEvent::WindowDeactivate ||
               event->type() == QEvent::UngrabMouse || event->type() == QEvent::Hide) {
        cancelInput();
    }
    return QWidget::event(event);
}

void Canvas::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.fillRect(rect(), Qt::black);
    if (m_view.media().isEmpty())
        return;
    p.setRenderHint(QPainter::SmoothPixmapTransform, m_view.mode() == Viewport::Mode::Fit || m_view.ratio() < 3);
    const auto target = m_view.rect();
    if (!m_image.isNull()) {
        if (m_image.hasAlphaChannel()) {
            static const auto checker = [] {
                QPixmap tile(24, 24);
                tile.fill(QColor(65, 68, 73));
                QPainter brush(&tile);
                brush.fillRect(0, 0, 12, 12, QColor(80, 83, 88));
                brush.fillRect(12, 12, 12, 12, QColor(80, 83, 88));
                return tile;
            }();
            p.fillRect(target.intersected(rect()), QBrush(checker));
        }
        p.drawImage(target, m_image, QRectF(m_image.rect()));
    } else if (m_frame.isValid()) {
        QVideoFrame::PaintOptions options;
        options.aspectRatioMode = Qt::IgnoreAspectRatio;
        m_frame.paint(&p, target, options);
    }
    p.setTransform(m_view.transform());
    p.setClipRect(QRectF(QPointF(), m_view.media()));
    m_plugins.paint(p);
}

void Canvas::resizeEvent(QResizeEvent *)
{
    m_view.resize(size(), devicePixelRatioF());
    changed();
}

void Canvas::wheelEvent(QWheelEvent *event)
{
    event->accept();
    if (!interactive() || !m_view.rect().contains(event->position()) || m_plugins.captured())
        return;
    const auto delta = event->angleDelta().y() ? event->angleDelta().y() : event->pixelDelta().y();
    if (delta) {
        m_view.zoom(std::pow(1.2, delta / 120.0), event->position());
        changed();
        hover(event->position());
    }
}

void Canvas::mousePressEvent(QMouseEvent *event)
{
    if (!interactive() || m_panButton || m_plugins.captured())
        return;
    if (!m_view.rect().contains(event->position())) {
        if (event->button() == Qt::LeftButton)
            m_plugins.standardAction(Alcor::StandardAction::Escape);
        return;
    }
    if (event->button() == Qt::LeftButton && m_plugins.press(m_view.toMedia(event->position()))) {
        setCursor(m_plugins.dragCursor());
        return;
    }
    if (m_view.canPan() && (event->button() == Qt::LeftButton || event->button() == Qt::MiddleButton)) {
        m_panButton = event->button();
        m_previous = event->position();
        setCursor(Qt::ClosedHandCursor);
    }
}

void Canvas::hover(QPointF pos)
{
    if (m_panButton || m_plugins.captured())
        return;
    if (interactive() && m_view.rect().contains(pos)) {
        if (auto cursor = m_plugins.cursor(m_view.toMedia(pos))) {
            setCursor(*cursor);
            return;
        }
        if (m_view.canPan()) {
            setCursor(Qt::OpenHandCursor);
            return;
        }
    }
    unsetCursor();
}

void Canvas::mouseMoveEvent(QMouseEvent *event)
{
    if (m_plugins.captured()) {
        m_plugins.drag(m_view.toMedia(event->position()));
    } else if (m_panButton) {
        m_view.pan(event->position() - m_previous);
        m_previous = event->position();
        changed();
    } else {
        hover(event->position());
    }
}

void Canvas::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && m_plugins.captured()) {
        m_plugins.drag(m_view.toMedia(event->position()));
        m_plugins.release(false);
    }
    if (event->button() == m_panButton)
        m_panButton = Qt::NoButton;
    hover(event->position());
}

void Canvas::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (!interactive() || event->button() != Qt::LeftButton || !m_view.rect().contains(event->position()))
        return;
    if (m_plugins.doubleClick(m_view.toMedia(event->position()))) {
        hover(event->position());
        return;
    }
    if (m_view.mode() == Viewport::Mode::Fit)
        m_view.original(event->position());
    else
        m_view.fit();
    changed();
    hover(event->position());
}

void Canvas::contextMenuEvent(QContextMenuEvent *event)
{
    if (!interactive() || m_plugins.captured())
        return;
    if (event->reason() == QContextMenuEvent::Keyboard)
        emit contextRequested(mapToGlobal(rect().center()), std::nullopt);
    else if (m_view.rect().contains(event->pos()))
        emit contextRequested(event->globalPos(), m_view.toMedia(event->pos()));
}
