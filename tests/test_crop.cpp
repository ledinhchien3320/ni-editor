#include <QtTest>
#include "crop.h"

using namespace ni;

static bool near(double a, double b, double eps) { return qAbs(a - b) <= eps; }

class TestCrop : public QObject {
    Q_OBJECT
private slots:
    void test_coverAtScaleOne() {
        CropState c;
        QRectF r = visibleSourcePolygon(c, QSize(6000, 4000), QSizeF(100, 100)).boundingRect();
        QVERIFY2(near(r.x(), 1000, 0.5) && near(r.y(), 0, 0.5) && near(r.width(), 4000, 0.5) && near(r.height(), 4000, 0.5),
                 qPrintable(QString("%1 %2 %3 %4").arg(r.x()).arg(r.y()).arg(r.width()).arg(r.height())));
    }
    void test_clampKeepsFrameCovered() {
        CropState c;
        c.center = QPointF(0, 0);
        CropState k = clampCrop(c, QSize(6000, 4000), QSizeF(100, 100));
        QVERIFY(near(k.center.x(), 1.0 / 3.0, 1e-6));
        QVERIFY(near(k.center.y(), 0.5, 1e-6));
        c.scale = 2;
        k = clampCrop(c, QSize(6000, 4000), QSizeF(100, 100));
        QRectF r = visibleSourcePolygon(k, QSize(6000, 4000), QSizeF(100, 100)).boundingRect();
        QVERIFY(QRectF(-0.01, -0.01, 6000.02, 4000.02).contains(r));
        QCOMPARE(k.scale, 2.0);
    }
    void test_scaleBelowOneRaised() {
        CropState c;
        c.scale = 0.5;
        QCOMPARE(clampCrop(c, QSize(6000, 4000), QSizeF(100, 100)).scale, 1.0);
    }
    void test_rotationRaisesScale() {
        CropState c;
        c.rotationDeg = 45;
        CropState k = clampCrop(c, QSize(4000, 4000), QSizeF(100, 100));
        QVERIFY2(near(k.scale, std::sqrt(2.0), 0.01), qPrintable(QString::number(k.scale)));
        QPolygonF poly = visibleSourcePolygon(k, QSize(4000, 4000), QSizeF(100, 100));
        for (auto p : poly) QVERIFY(p.x() >= -0.5 && p.x() <= 4000.5 && p.y() >= -0.5 && p.y() <= 4000.5);
    }
    void test_flipMirrors() {
        CropState c;
        c.flipH = true;
        QTransform t = imageToFrame(c, QSize(4000, 4000), QSizeF(100, 100));
        QVERIFY(t.map(QPointF(0, 2000)).x() > 50);
        c.flipH = false;
        QVERIFY(imageToFrame(c, QSize(4000, 4000), QSizeF(100, 100)).map(QPointF(0, 2000)).x() < 50);
    }
    void test_autoFillFocus() {
        CropState c = autoFill(QSize(4000, 6000), QSizeF(100, 100), QPointF(0.5, 0.2));
        QVERIFY(near(c.center.y(), 1.0 / 3.0, 1e-6));
        QVERIFY(near(c.center.x(), 0.5, 1e-6));
        QCOMPARE(c.scale, 1.0);
        QVERIFY(!c.userAdjusted);
    }
    void test_effectiveDpi() {
        CropState c;
        QVERIFY(near(effectiveDpi(c, QSize(3600, 3600), QSizeF(100, 100)), 914.4, 0.5));
        c.scale = 4;
        double d = effectiveDpi(c, QSize(3600, 3600), QSizeF(100, 100));
        QVERIFY(near(d, 228.6, 0.5));
        QCOMPARE(resolutionLevel(d), ResolutionLevel::Warn);
        QCOMPARE(resolutionLevel(199.9), ResolutionLevel::Bad);
        QCOMPARE(resolutionLevel(300), ResolutionLevel::Ok);
    }
    void test_cropFromSourceRectRoundTrip() {
        QRectF src(500, 300, 2000, 1500);
        CropState c = cropFromSourceRect(src, QSize(6000, 4000), QSizeF(200, 150), 0, false, false);
        QRectF r = visibleSourcePolygon(c, QSize(6000, 4000), QSizeF(200, 150)).boundingRect();
        QVERIFY2(near(r.x(), 500, 1) && near(r.y(), 300, 1) && near(r.width(), 2000, 1) && near(r.height(), 1500, 1),
                 qPrintable(QString("%1 %2 %3 %4").arg(r.x()).arg(r.y()).arg(r.width()).arg(r.height())));
        CropState f = cropFromSourceRect(src, QSize(6000, 4000), QSizeF(200, 150), 0, true, false);
        QRectF rf = visibleSourcePolygon(f, QSize(6000, 4000), QSizeF(200, 150)).boundingRect();
        QVERIFY(near(rf.x(), 500, 1) && near(rf.width(), 2000, 1));
        QVERIFY(f.flipH);
    }
};
QTEST_GUILESS_MAIN(TestCrop)
#include "test_crop.moc"
