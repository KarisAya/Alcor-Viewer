#include "controls.h"

#include <QIconEngine>
#include <QMenu>
#include <QMetaEnum>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QStyle>

namespace Controls {
namespace {
class LineIcon final : public QIconEngine {
public:
    explicit LineIcon(Symbol symbol) : m_symbol(symbol) {}
    QIconEngine *clone() const override { return new LineIcon(m_symbol); }
    QPixmap scaledPixmap(const QSize &size, QIcon::Mode mode, QIcon::State state, qreal dpr) override
    {
        return pixmap(size * dpr, mode, state);
    }
    QPixmap pixmap(const QSize &size, QIcon::Mode mode, QIcon::State state) override
    {
        QPixmap result(size);
        result.fill(Qt::transparent);
        QPainter p(&result);
        paint(&p, result.rect(), mode, state);
        return result;
    }
    void paint(QPainter *p, const QRect &rect, QIcon::Mode mode, QIcon::State) override
    {
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        p->translate(rect.topLeft());
        p->scale(rect.width() / 24., rect.height() / 24.);
        const QColor ink = mode == QIcon::Disabled ? QColor(132, 132, 132) : QColor(241, 241, 241);
        p->setPen(QPen(ink, 1.65, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p->setBrush(Qt::NoBrush);
        auto lines = [p](QPolygonF points) { p->drawPolyline(points); };
        auto box = [p](qreal x, qreal y, qreal w, qreal h, qreal r = 2.) {
            p->drawRoundedRect(QRectF(x, y, w, h), r, r);
        };
        switch (m_symbol) {
        case Symbol::Copy:
            box(8, 3, 12, 14);
            lines({{5,7},{4,7},{4,19},{6,21},{15,21},{15,20}});
            break;
        case Symbol::Trash:
            lines({{3,6},{21,6}});
            lines({{6,6},{7,21},{17,21},{18,6}});
            lines({{9,5},{9,3},{15,3},{15,5}});
            lines({{10,10},{10.4,17}});
            lines({{14,10},{13.6,17}});
            break;
        case Symbol::Path:
            p->translate(12, 12);
            p->rotate(-40);
            box(-11, -4, 9, 8, 3);
            box(2, -4, 9, 8, 3);
            lines({{-5,0},{5,0}});
            break;
        case Symbol::Save:
            lines({{4,3},{17,3},{21,7},{21,21},{3,21},{3,3},{4,3}});
            lines({{7,3},{7,9},{16,9},{16,3}});
            lines({{7,21},{7,14},{17,14},{17,21}});
            break;
        case Symbol::Folder:
            lines({{3,19},{3,5},{10,5},{12,8},{20,8},{20,10}});
            lines({{3,19},{6,11},{22,11},{19,19},{3,19}});
            break;
        case Symbol::Settings:
            p->translate(12, 12);
            p->drawEllipse(QPointF(), 3, 3);
            for (int i = 0; i < 8; ++i) {
                lines({{-3.1,-7.48},{-2,-7.9},{-1.6,-10},{1.6,-10},{2,-7.9},{3.1,-7.48}});
                p->rotate(45);
            }
            break;
        case Symbol::Extensions: {
            QPainterPath path;
            path.moveTo(3, 7);
            path.lineTo(9, 7);
            path.cubicTo(6, 0, 17, 0, 14, 7);
            path.lineTo(19, 7);
            path.lineTo(19, 12);
            path.cubicTo(25, 9, 25, 19, 19, 16);
            path.lineTo(19, 21);
            path.lineTo(13, 21);
            path.cubicTo(16, 15, 6, 15, 9, 21);
            path.lineTo(3, 21);
            path.lineTo(3, 16);
            path.cubicTo(9, 19, 9, 9, 3, 12);
            path.closeSubpath();
            p->drawPath(path);
            break;
        }
        case Symbol::Previous: lines({{15,5},{8,12},{15,19}}); break;
        case Symbol::Next: lines({{9,5},{16,12},{9,19}}); break;
        case Symbol::Down: lines({{5,9},{12,16},{19,9}}); break;
        case Symbol::Minimize: lines({{4,12},{20,12}}); break;
        case Symbol::Maximize: box(4,4,16,16,1); break;
        case Symbol::RestoreWindow:
            box(4,8,12,12,1);
            lines({{8,8},{8,4},{20,4},{20,16},{16,16}});
            break;
        case Symbol::Close:
            lines({{4,4},{20,20}});
            lines({{20,4},{4,20}});
            break;
        case Symbol::Fit:
            box(2, 4, 20, 16);
            lines({{6,10},{6,8},{9,8}});
            lines({{15,8},{18,8},{18,10}});
            lines({{6,14},{6,16},{9,16}});
            lines({{15,16},{18,16},{18,14}});
            break;
        case Symbol::Original:
            box(1.6, 4, 20.8, 16);
            lines({{6,10},{8,8.5},{8,15.5}});
            lines({{14,10},{16,8.5},{16,15.5}});
            p->drawPoint(QPointF(12, 11));
            p->drawPoint(QPointF(12, 14));
            break;
        case Symbol::ZoomIn:
        case Symbol::ZoomOut:
            p->drawEllipse(QPointF(10,10), 7, 7);
            lines({{15,15},{21,21}});
            lines({{7,10},{13,10}});
            if (m_symbol == Symbol::ZoomIn)
                lines({{10,7},{10,13}});
            break;
        case Symbol::Fullscreen:
            lines({{4,20},{20,4}});
            lines({{11,4},{20,4},{20,13}});
            lines({{4,11},{4,20},{13,20}});
            break;
        case Symbol::Restore:
            lines({{20,4},{14,10}});
            lines({{14,3},{14,10},{21,10}});
            lines({{4,20},{10,14}});
            lines({{3,14},{10,14},{10,21}});
            break;
        case Symbol::Image:
            box(2, 4, 20, 16);
            p->drawEllipse(QPointF(8, 9), 1.5, 1.5);
            lines({{3,18},{9,13},{12,16},{17,11},{22,16}});
            break;
        case Symbol::Animation:
            lines({{3,15},{3,3},{18,3}});
            box(6, 6, 16, 15);
            p->drawPolygon(QPolygonF{{12,10},{17,13.5},{12,17}});
            break;
        case Symbol::Video:
            box(2, 4, 20, 16);
            p->drawPolygon(QPolygonF{{10,8},{16,12},{10,16}});
            break;
        case Symbol::Camera:
            lines({{2,8},{3.5,6.5},{7,6.5},{9,3.5},{15,3.5},{17,6.5},{20.5,6.5},
                   {22,8},{22,19},{20.5,20.5},{3.5,20.5},{2,19},{2,8}});
            p->drawEllipse(QPointF(12,13), 4.2, 4.2);
            break;
        case Symbol::Dimensions:
            box(3, 4, 18, 16);
            lines({{7,11},{7,8},{10,8}});
            lines({{14,16},{17,16},{17,13}});
            break;
        case Symbol::Play:
            p->setBrush(ink);
            p->drawPolygon(QPolygonF{{6,4},{20,12},{6,20}});
            break;
        case Symbol::Pause:
            p->setBrush(ink);
            p->setPen(Qt::NoPen);
            box(5.5, 4, 4.5, 16, 1.6);
            box(14, 4, 4.5, 16, 1.6);
            break;
        case Symbol::Volume:
        case Symbol::Muted:
            p->drawPolygon(QPolygonF{{2,9},{6,9},{11,5},{11,19},{6,15},{2,15}});
            if (m_symbol == Symbol::Muted) {
                lines({{15,9},{21,15}});
                lines({{15,15},{21,9}});
            } else {
                p->drawArc(QRectF(4,5,13,14), -42*16, 84*16);
                p->drawArc(QRectF(0,1,21,22), -44*16, 88*16);
            }
            break;
        case Symbol::Back10:
        case Symbol::Ahead30: {
            const bool back = m_symbol == Symbol::Back10;
            p->drawArc(QRectF(3,4,18,19), 25*16, 130*16);
            if (back)
                lines({{4,4},{4,10},{10,10}});
            else
                lines({{20,4},{20,10},{14,10}});
            auto font = p->font();
            font.setPixelSize(12);
            font.setWeight(QFont::DemiBold);
            p->setFont(font);
            p->drawText(QRectF(0,10,24,14), Qt::AlignCenter, back ? "10" : "30");
            break;
        }
        }
        p->restore();
    }
private:
    Symbol m_symbol;
};
constexpr int knob = 18;
}

QIcon icon(Symbol symbol)
{
    return QIcon(new LineIcon(symbol));
}

QIcon icon(const QString &name)
{
    const int value = QMetaEnum::fromType<Symbol>().keyToValue(name.toLatin1().constData());
    return value < 0 ? QIcon{} : icon(static_cast<Symbol>(value));
}

Slider::Slider(QWidget *parent) : QSlider(Qt::Horizontal, parent)
{
    setFixedHeight(26);
    setMinimumWidth(48);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::TabFocus);
}

void Slider::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const qreal y = height() / 2.;
    const auto start = QPointF(knob / 2, y);
    const auto end = QPointF(width() - knob / 2, y);
    const auto here = start + QPointF(QStyle::sliderPositionFromValue(minimum(), maximum(), sliderPosition(),
                                                                        width() - knob, isRightToLeft()), 0);
    const auto accent = isEnabled() ? QColor("#77bdf2") : QColor("#777777");
    p.setPen(QPen(isEnabled() ? QColor("#9c9c9c") : QColor("#555555"), 3.5, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(start, end);
    p.setPen(QPen(accent, 3.5, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(isRightToLeft() ? end : start, here);
    p.setPen(QPen(hasFocus() ? QColor("#eeeeee") : QColor("#555555"), 1));
    p.setBrush(QColor("#424242"));
    p.drawEllipse(here, 8.5, 8.5);
    p.setPen(Qt::NoPen);
    p.setBrush(accent);
    const qreal radius = isSliderDown() ? 4 : underMouse() ? 6 : 5;
    p.drawEllipse(here, radius, radius);
}

void Slider::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        setSliderDown(true);
        moveTo(event->position().x());
    }
}

void Slider::mouseMoveEvent(QMouseEvent *event)
{
    if (isSliderDown())
        moveTo(event->position().x());
}

void Slider::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && isSliderDown()) {
        moveTo(event->position().x());
        setSliderDown(false);
    }
}

void Slider::moveTo(qreal x)
{
    setSliderPosition(QStyle::sliderValueFromPosition(minimum(), maximum(), qRound(x) - knob / 2,
                                                      width() - knob, isRightToLeft()));
}

QString toolTip(const QString &title, const QKeySequence &shortcut)
{
    return shortcut.isEmpty() ? title : title + "  " + shortcut.toString(QKeySequence::NativeText);
}

QString viewerStyle()
{
    return QStringLiteral(R"(
        QMainWindow, #centralwidget, #pages, #welcome { background: #000; }
        #header { background: #202020; }
        #tools { background: transparent; border: none; padding: 0; spacing: 3px; }
        #caption { color: #dedede; font-size: 12px; }
        #heading { color: #f5f5f5; }
        #hint { color: #b8b8b8; font-size: 14px; }
        #choose { background: #83caff; color: #101820; border: 1px solid transparent;
                  padding: 0 12px; border-radius: 6px; font-size: 14px; }
        #choose:hover { background: #9fd6ff; }
        #choose:pressed { background: #65afe6; }
        #choose:focus { border-color: #fff; }
        #footer { background: #242424; }
        #footer QLabel { color: #d4d4d4; font-size: 12px; }
        #footer #index { color: #b3b3b3; }
        #footer QFrame[divider="true"] { background: #454545; }
        QToolButton { background: transparent; color: #f1f1f1; border-radius: 5px;
                      padding: 0; border: 1px solid transparent; font-size: 13px; }
        QToolButton::menu-indicator { image: none; width: 0; }
        #extensions, #zoomPercent { background: #343434; }
        #extensions { padding: 0 9px; }
        #zoomPercent { font-size: 12px; padding: 0 7px; }
        QToolButton:hover, #zoomPercent:hover, #extensions:hover { background: #414141; }
        QToolButton:checked { background: #364e62; }
        QToolButton:pressed, #zoomPercent:pressed, #extensions:pressed { background: #505050; }
        QToolButton:disabled { color: #808080; }
        QToolButton:focus { border-color: #b4dfff; }
        #windowButtons QToolButton { border-radius: 0; }
        #windowClose:hover { background: #c42b1c; }
        #windowClose:pressed { background: #a62317; }
        #tools QToolButton { min-width: 34px; min-height: 32px; padding: 0 3px; }
        #previous, #next { background: rgba(31,31,31,200); border: 1px solid rgba(255,255,255,35);
                           border-radius: 9px; }
        #previous:hover, #next:hover { background: rgba(60,60,60,235); }
        #previous:pressed, #next:pressed { background: #202020; }
        #playback, #volumePanel, #notice { background: rgba(44,44,44,246); border: 1px solid #161616;
                                          border-radius: 10px; color: #f6f6f6; }
        #playback QLabel, #volumePanel QLabel { color: #f5f5f5; font-size: 13px; }
        #playback QLabel:disabled { color: #888; }
        #notice { padding: 9px 16px; font-size: 13px; }
        QToolTip { color: #f3f3f3; background: #303030; border: 1px solid #505050; padding: 5px; }
    )");
}

void styleMenu(QMenu *menu)
{
    menu->setAttribute(Qt::WA_TranslucentBackground);
    menu->setWindowFlag(Qt::FramelessWindowHint);
    menu->setStyleSheet(QStringLiteral(R"(
        QMenu { background-color: #2c2c2c; color: #f5f5f5; padding: 5px;
                border: 1px solid #464646; border-radius: 9px; font-size: 13px; }
        QMenu::item { padding: 8px 14px 8px 16px; border-radius: 5px; background: transparent; }
        QMenu::item:selected { background: #414141; }
        QMenu::item:disabled { color: #aaa; }
        QMenu::separator { height: 1px; background: #474747; margin: 4px 6px; }
        QMenu::icon { padding-left: 8px; }
        QMenu::indicator { width: 10px; height: 10px; margin-left: 9px; }
        QMenu::indicator:checked { border-radius: 5px; background-color: #77bdf2; }
    )"));
}
}
