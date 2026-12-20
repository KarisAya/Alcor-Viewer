#include "ui/mainwindow.h"

#include <QApplication>
#include <QLabel>
#include <QStandardPaths>
#include <QStyleHints>
#include <QTest>
#include <QToolButton>
#include <QWindow>
#include <qt_windows.h>
#include <string>

namespace {
void checkFrame(HWND hwnd)
{
    RECT frame{}, client{};
    POINT origin{};
    QVERIFY(GetWindowRect(hwnd, &frame));
    QVERIFY(GetClientRect(hwnd, &client));
    QVERIFY(ClientToScreen(hwnd, &origin));
    QCOMPARE(origin.x, frame.left);
    QCOMPARE(origin.y, frame.top);
    QCOMPARE(origin.x + client.right, frame.right);
    QCOMPARE(origin.y + client.bottom, frame.bottom);
}

// QWidget::grab alone cannot detect a native caption painted over the header.
QImage nativeHeader(HWND hwnd, QSize pixels)
{
    const auto dc = GetDC(hwnd);
    const auto surface = CreateCompatibleDC(dc);
    const auto bitmap = CreateCompatibleBitmap(dc, pixels.width(), pixels.height());
    const auto previous = SelectObject(surface, bitmap);
    const bool printed = PrintWindow(hwnd, surface, PW_RENDERFULLCONTENT);
    SelectObject(surface, previous);
    const auto image = printed ? QImage::fromHBITMAP(bitmap) : QImage();
    DeleteObject(bitmap);
    DeleteDC(surface);
    ReleaseDC(hwnd, dc);
    return image;
}

int hitTest(MainWindow &window, QPoint logical)
{
    const auto hwnd = reinterpret_cast<HWND>(window.winId());
    const auto pixel = logical * window.devicePixelRatioF();
    POINT point{pixel.x(), pixel.y()};
    ClientToScreen(hwnd, &point);
    return int(SendMessageW(hwnd, WM_NCHITTEST, 0, MAKELPARAM(point.x, point.y)));
}
}

class WindowFrame final : public QObject {
    Q_OBJECT
private slots:
    void firstClick()
    {
        MainWindow window;
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        const auto hwnd = reinterpret_cast<HWND>(window.winId());
        auto header = window.findChild<QWidget *>("header");
        QVERIFY(header && header->isVisible());
        QVERIFY(!(GetWindowLongPtrW(hwnd, GWL_STYLE) & WS_CAPTION));
        checkFrame(hwnd);
        // Exposure can precede the first composited frame on an isolated desktop.
        // Verify that Windows displays the Qt header before sending any input.
        auto expected = header->grab().toImage().convertToFormat(QImage::Format_RGB32);
        expected.setDevicePixelRatio(1); // PrintWindow returns physical pixels.
        QVERIFY(expected.pixelColor(0, 0).lightness() < 128);
        QTRY_COMPARE_WITH_TIMEOUT(nativeHeader(hwnd, expected.size()), expected, 2000);
        SendMessageW(hwnd, WM_NCACTIVATE, FALSE, 0);
        SendMessageW(hwnd, WM_NCACTIVATE, TRUE, 0);
        QTest::mouseClick(window.windowHandle(), Qt::LeftButton, {}, {50, 120});
        QCoreApplication::processEvents();
        checkFrame(hwnd);
        const auto after = nativeHeader(hwnd, expected.size());
        const auto directory = qEnvironmentVariable("ALCOR_TEST_SCREENSHOTS");
        if (!directory.isEmpty())
            QVERIFY(after.save(directory + "/frame-after-click.png"));
        QCOMPARE(after, expected);
    }

    void resizeGrips()
    {
        MainWindow window;
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        const auto hwnd = reinterpret_cast<HWND>(window.winId());
        const int x = window.width() - 1, y = window.height() - 1;
        const struct { QPoint point; int hit; LPCTSTR cursor; } grips[] = {
            {{0, 0}, HTTOPLEFT, IDC_SIZENWSE}, {{x / 2, 0}, HTTOP, IDC_SIZENS},
            {{x, 0}, HTTOPRIGHT, IDC_SIZENESW}, {{0, y / 2}, HTLEFT, IDC_SIZEWE},
            {{x, y / 2}, HTRIGHT, IDC_SIZEWE}, {{0, y}, HTBOTTOMLEFT, IDC_SIZENESW},
            {{x / 2, y}, HTBOTTOM, IDC_SIZENS}, {{x, y}, HTBOTTOMRIGHT, IDC_SIZENWSE}
        };
        for (const auto &grip : grips) {
            QCOMPARE(hitTest(window, grip.point), grip.hit);
            SendMessageW(hwnd, WM_SETCURSOR, WPARAM(hwnd), MAKELPARAM(grip.hit, WM_MOUSEMOVE));
            QCOMPARE(GetCursor(), LoadCursor(nullptr, grip.cursor));
        }
        QCOMPARE(hitTest(window, window.rect().center()), HTCLIENT);
    }

    void windowButtons()
    {
        MainWindow window;
        window.resize(460, 300);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        const auto hwnd = reinterpret_cast<HWND>(window.winId());
        auto caption = window.findChild<QLabel *>("caption");
        auto plugins = window.findChild<QToolButton *>("extensions");
        auto minimize = window.findChild<QToolButton *>("windowMinimize");
        auto maximize = window.findChild<QToolButton *>("windowMaximize");
        auto close = window.findChild<QToolButton *>("windowClose");
        QVERIFY(caption && plugins && minimize && maximize && close);
        auto center = [&](QWidget *w) { return w->mapTo(&window, w->rect().center()); };
        QCOMPARE(hitTest(window, center(caption)), HTCAPTION);
        for (auto button : {plugins, minimize, maximize, close}) {
            QVERIFY(button->isVisible() && button->isEnabled());
            QCOMPARE(window.childAt(center(button)), button);
            QCOMPARE(hitTest(window, center(button)), HTCLIENT);
        }
        const auto normal = window.size();
        QTest::mouseClick(maximize, Qt::LeftButton);
        QTRY_VERIFY(window.isMaximized() && IsZoomed(hwnd));
        checkFrame(hwnd);
        QCOMPARE(hitTest(window, {1, 1}), HTCAPTION);
        QTest::keyClick(&window, Qt::Key_F11);
        QTRY_VERIFY(window.isFullScreen() && !close->isVisible());
        QCOMPARE(hitTest(window, {1, 1}), HTCLIENT);
        QTest::keyClick(&window, Qt::Key_Escape);
        QTRY_VERIFY(window.isMaximized() && close->isVisible());
        QTest::mouseClick(maximize, Qt::LeftButton);
        QTRY_COMPARE(window.size(), normal);
        checkFrame(hwnd);
        SendMessageW(hwnd, WM_NCLBUTTONDBLCLK, HTCAPTION, 0);
        QTRY_VERIFY(window.isMaximized() && IsZoomed(hwnd));
        SendMessageW(hwnd, WM_NCLBUTTONDBLCLK, HTCAPTION, 0);
        QTRY_COMPARE(window.size(), normal);
        QTest::mouseClick(minimize, Qt::LeftButton);
        QTRY_VERIFY(IsIconic(hwnd));
        window.showNormal();
        QTRY_VERIFY(!IsIconic(hwnd));
        QTest::mouseClick(close, Qt::LeftButton);
        QVERIFY(!window.isVisible());
    }
};

int main(int argc, char **argv)
{
    // Use the real Windows platform plugin without moving the user's pointer or
    // activating test windows on their desktop. Never switch the input desktop.
    const auto original = GetThreadDesktop(GetCurrentThreadId());
    const auto name = L"AlcorWindowTest-" + std::to_wstring(GetCurrentProcessId());
    const auto desktop = CreateDesktopW(name.c_str(), nullptr, nullptr, 0, GENERIC_ALL, nullptr);
    if (!desktop || !SetThreadDesktop(desktop)) {
        qWarning("Cannot create isolated desktop for Windows tests (%lu)", GetLastError());
        return 77;
    }
    int result;
    {
        QApplication app(argc, argv);
        app.styleHints()->setColorScheme(Qt::ColorScheme::Dark);
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName("AlcorViewerTests");
        WindowFrame tests;
        result = QTest::qExec(&tests, argc, argv);
    }
    SetThreadDesktop(original);
    CloseDesktop(desktop);
    return result;
}

#include "window_frame.moc"
