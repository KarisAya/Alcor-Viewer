#pragma once

#include <QFrame>
#include <alcor/media.h>

class Canvas;
class QLabel;
class QSlider;
class QToolButton;

class ViewBar final : public QFrame {
    Q_OBJECT
public:
    ViewBar(Canvas *canvas, QAction *fit, QAction *original, QAction *zoomOut,
            QAction *zoomIn, QAction *fullscreen, QWidget *parent);
    void setFile(const QString &format, QSize size, qint64 bytes, Alcor::MediaMode mode);
    void setPosition(int position, int count);
    void setPreview(const QString &text);
    void updateZoom();

protected:
    void resizeEvent(QResizeEvent *) override;

private:
    void fitContents();
    Canvas *m_canvas;
    QAction *m_fit;
    QAction *m_original;
    QLabel *m_format;
    QLabel *m_dimensions;
    QLabel *m_bytes;
    QLabel *m_mediaIcon;
    QLabel *m_index;
    QLabel *m_preview;
    QToolButton *m_toggle;
    QToolButton *m_percent;
    QToolButton *m_zoomOut;
    QToolButton *m_zoomIn;
    QSlider *m_zoom;
    QList<QWidget *> m_extra;
};
