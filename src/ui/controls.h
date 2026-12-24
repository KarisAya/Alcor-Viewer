#pragma once

#include <QIcon>
#include <QKeySequence>
#include <QSlider>

class QMenu;

namespace Controls {
Q_NAMESPACE
enum class Symbol {
    Copy, Trash, Path, Save, Folder, Extensions, Previous, Next, Fit, Original,
    ZoomOut, ZoomIn, Fullscreen, Restore, Image, Video, Camera, Dimensions, Play, Pause,
    Volume, Muted, Back10, Ahead30, Down, Minimize, Maximize, RestoreWindow, Close, Animation, Settings
};
Q_ENUM_NS(Symbol)
QIcon icon(Symbol symbol);
QIcon icon(const QString &name);
QString toolTip(const QString &title, const QKeySequence &shortcut);
QString viewerStyle();
void styleMenu(QMenu *menu);

// Clicking anywhere on the track starts a drag at that position.
class Slider final : public QSlider {
public:
    explicit Slider(QWidget *parent);
protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
private:
    void moveTo(qreal x);
};
}
