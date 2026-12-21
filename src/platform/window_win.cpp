#include "ui/mainwindow.h"
#include "ui/controls.h"
#include "ui_mainwindow.h"

#include <QHBoxLayout>
#include <QToolButton>
#include <QWindow>
#include <qt_windows.h>

using Controls::Symbol;

void MainWindow::setupWindowButtons()
{
    ui->headerLayout->setContentsMargins(8, 0, 0, 0);
    auto buttons = new QWidget(ui->header);
    buttons->setObjectName("windowButtons");
    auto row = new QHBoxLayout(buttons);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(0);
    ui->headerLayout->addWidget(buttons);
    auto addButton = [this, row, buttons](const char *id, const QString &title, Symbol symbol, auto action) {
        auto button = new QToolButton(buttons);
        button->setObjectName(id);
        button->setFixedSize(46, ui->header->height());
        button->setIconSize({15, 15});
        button->setIcon(Controls::icon(symbol));
        button->setAccessibleName(title);
        button->setToolTip(title);
        button->setFocusPolicy(Qt::NoFocus);
        row->addWidget(button);
        connect(button, &QToolButton::clicked, this, action);
        return button;
    };
    addButton("windowMinimize", tr("Minimize"), Symbol::Minimize, &QWidget::showMinimized);
    m_maximize = addButton("windowMaximize", tr("Maximize"), Symbol::Maximize,
                           [this] { isMaximized() ? showNormal() : showMaximized(); });
    addButton("windowClose", tr("Close"), Symbol::Close, &QWidget::close);
}

bool MainWindow::nativeEvent(const QByteArray &eventType, void *message, qintptr *result)
{
    if (eventType != "windows_generic_MSG" || !isVisible() || isFullScreen())
        return QMainWindow::nativeEvent(eventType, message, result);

    const auto msg = static_cast<const MSG *>(message);
    if (!isMaximized() && (msg->message == WM_NCLBUTTONDOWN || msg->message == WM_SETCURSOR)) {
        // Without WS_THICKFRAME, Windows leaves both cursor and sizing to us.
        // The eight Win32 resize hit codes are consecutive from HTLEFT.
        static const struct {
            Qt::Edges edges;
            LPCTSTR cursor;
        } grips[] = {{Qt::LeftEdge, IDC_SIZEWE},
                     {Qt::RightEdge, IDC_SIZEWE},
                     {Qt::TopEdge, IDC_SIZENS},
                     {Qt::TopEdge | Qt::LeftEdge, IDC_SIZENWSE},
                     {Qt::TopEdge | Qt::RightEdge, IDC_SIZENESW},
                     {Qt::BottomEdge, IDC_SIZENS},
                     {Qt::BottomEdge | Qt::LeftEdge, IDC_SIZENESW},
                     {Qt::BottomEdge | Qt::RightEdge, IDC_SIZENWSE}};
        const auto hit = msg->message == WM_SETCURSOR ? LOWORD(msg->lParam) : msg->wParam;
        if (hit >= HTLEFT && hit <= HTBOTTOMRIGHT) {
            const auto &grip = grips[hit - HTLEFT];
            if (msg->message == WM_SETCURSOR) {
                SetCursor(LoadCursor(nullptr, grip.cursor));
                *result = TRUE;
                return true;
            }
            *result = 0;
            return windowHandle()->startSystemResize(grip.edges);
        }
    }
    if (msg->message == WM_NCHITTEST) {
        // Hit-test in client pixels so negative monitor origins and fractional DPI
        // don't shift the resize strip or turn the caption buttons into drag areas.
        const auto screen = MAKEPOINTS(msg->lParam);
        POINT point{screen.x, screen.y};
        ScreenToClient(msg->hwnd, &point);
        const auto dpr = devicePixelRatioF();
        if (!isMaximized()) {
            RECT area{};
            GetClientRect(msg->hwnd, &area);
            const int grip = qRound(5 * dpr);
            const bool left = point.x < grip, right = point.x >= area.right - grip;
            const bool top = point.y < grip, bottom = point.y >= area.bottom - grip;
            if (left || right || top || bottom) {
                if (left)
                    *result = top ? HTTOPLEFT : bottom ? HTBOTTOMLEFT : HTLEFT;
                else if (right)
                    *result = top ? HTTOPRIGHT : bottom ? HTBOTTOMRIGHT : HTRIGHT;
                else
                    *result = top ? HTTOP : HTBOTTOM;
                return true;
            }
        }
        const auto target = childAt(int(point.x / dpr), int(point.y / dpr));
        if (target == ui->header || target == ui->tools) {
            *result = HTCAPTION;
            return true;
        }
    }
    return QMainWindow::nativeEvent(eventType, message, result);
}
