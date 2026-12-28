#pragma once

#include <QIcon>
#include <QKeySequence>
#include <QSlider>

class QMenu;

namespace Controls {
enum class Symbol {
    Copy,
    Trash,
    Save,
    Print,
    Path,
    Folder,
    Extensions,
    Previous,
    Next,
    Fit,
    Original,
    ZoomOut,
    ZoomIn,
    Fullscreen,
    Restore,
    Image,
    Video,
    Dimensions,
    Play,
    Pause,
    Volume,
    Muted,
    Back10,
    Ahead30,
    Down,
    Minimize,
    Maximize,
    RestoreWindow,
    Close,
    Animation,
    Settings
};
QIcon icon(Symbol symbol);
QString toolTip(const QString& title, const QKeySequence& shortcut);
QString viewerStyle();
void styleMenu(QMenu* menu);

// Clicking anywhere on the track starts a drag at that position.
class Slider final : public QSlider {
   public:
    explicit Slider(QWidget* parent);

   protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

   private:
    void moveTo(qreal x);
};
}  // namespace Controls
