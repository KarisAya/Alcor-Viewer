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
        QCOMPARE(view.ratio(), 0.5);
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
    }
};
QTEST_MAIN(ViewerTests)
#include "viewer_tests.moc"
