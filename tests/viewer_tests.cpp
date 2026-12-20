#include <QTest>
#include "canvas/viewport.h"

class ViewerTests final : public QObject {
    Q_OBJECT
private slots:
    void viewport()
    {
        Viewport view;
        view.resize({800, 600}, 1.5);
        view.reset({2400, 1800});
        QCOMPARE(view.mode(), Viewport::Mode::Original);
        QCOMPARE(view.ratio(), 1.0);
        QCOMPARE(view.rect(), QRectF(-400, -300, 1600, 1200));
        view.fit();
        QCOMPARE(view.ratio(), 0.5);
        QCOMPARE(view.rect(), QRectF(0, 0, 800, 600));
        view.original(view.center());
        QCOMPARE(view.scale(), 1.0 / 1.5);
        const QPointF anchor(250, 180);
        const auto pixel = view.toMedia(anchor);
        view.zoom(1.2, anchor);
        QVERIFY(QLineF(view.transform().map(pixel), anchor).length() < 0.01);
        const auto center = view.toMedia(view.center());
        view.resize({780, 570}, 2);
        QCOMPARE(view.ratio(), 1.2);
        QVERIFY(QLineF(view.toMedia(view.center()), center).length() < 0.01);
        view.pan({10000, -10000});
        QCOMPARE(view.rect().left(), 0.0);
        QCOMPARE(view.rect().bottom(), 570.0);
        view.reset({240, 160});
        QCOMPARE(view.ratio(), 1.0);
        QCOMPARE(view.rect().center(), view.center());
        view.fit();
        QCOMPARE(view.ratio(), 6.5);
        QCOMPARE(view.rect(), QRectF(0, 25, 780, 520));
        view.resize({960, 360}, 1.25);
        QCOMPARE(view.rect(), QRectF(210, 0, 540, 360));
        view.original(view.center());
        QCOMPARE(view.rect(), QRectF(384, 116, 192, 128));
    }

    void tinyImage()
    {
        Viewport view;
        view.resize({1000, 700}, 1);
        view.reset({2, 1});
        view.fit();
        QCOMPARE(view.rect(), QRectF(0, 100, 1000, 500));
        view.zoom(0.9, view.center());
        QCOMPARE(view.ratio(), 450.0);
    }
};
QTEST_MAIN(ViewerTests)
#include "viewer_tests.moc"
