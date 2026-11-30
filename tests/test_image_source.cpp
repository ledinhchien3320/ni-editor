#include <QtTest>
#include <QTemporaryDir>
#include <QElapsedTimer>
#include "image_source.h"
#include "display_profile.h"

using namespace ni;

class TestImageSource : public QObject {
    Q_OBJECT
    QTemporaryDir tmp;
    QString big, adobe, untagged;
private slots:
    void initTestCase() {
        QImage b(6000, 4000, QImage::Format_RGB32);
        b.fill(QColor(120, 130, 140));
        big = tmp.filePath("big.png");
        QVERIFY(b.save(big));
        QImage a(16, 16, QImage::Format_RGB32);
        a.fill(QColor(0, 255, 0));
        a.setColorSpace(QColorSpace::AdobeRgb);
        adobe = tmp.filePath("adobe.png");
        QVERIFY(a.save(adobe));
        QImage u(16, 16, QImage::Format_RGB32);
        u.fill(Qt::blue);
        untagged = tmp.filePath("untagged.png");
        QVERIFY(u.save(untagged));
    }
    void test_exifOrientationApplied() {
        ImageProvider p(tmp.filePath("cache"));
        const QString f = QString(NI_TEST_DATA) + "/exif_rot6.jpg";
        ImageInfo i = p.info(f);
        QVERIFY(i.exists);
        QCOMPARE(i.sizePx, QSize(200, 400));
        QVERIFY(i.portrait());
        QImage pr = p.proxy(f);
        QCOMPARE(pr.size(), QSize(200, 400));
        QColor tl = pr.pixelColor(5, 5);
        QVERIFY2(tl.green() > 200 && tl.red() < 60, qPrintable(tl.name()));
    }
    void test_proxyMaxEdge() {
        ImageProvider p(tmp.filePath("cache2"));
        QImage pr = p.proxy(big, 2560);
        QCOMPARE(pr.size(), QSize(2560, 1707));
        QElapsedTimer t;
        t.start();
        QImage again = p.proxy(big, 2560);
        QVERIFY(t.elapsed() < 50);
        QCOMPARE(again.size(), pr.size());
    }
    void test_diskCacheReused() {
        const QString dir = tmp.filePath("cache3");
        { ImageProvider p(dir); p.proxy(big, 1024); }
        QVERIFY(!QDir(dir).entryList(QDir::Files).isEmpty());
        ImageProvider p2(dir);
        QElapsedTimer t;
        t.start();
        QCOMPARE(p2.proxy(big, 1024).width(), 1024);
        QVERIFY(t.elapsed() < 200);
    }
    void test_cmykAndUntaggedConverted() {
        ImageProvider p(tmp.filePath("cache4"));
        QImage c = p.proxy(QString(NI_TEST_DATA) + "/cmyk_red.jpg");
        QVERIFY(!c.isNull());
        QColor px = c.pixelColor(4, 4);
        QVERIFY2(px.red() > 180 && px.green() < 90 && px.blue() < 90, qPrintable(px.name()));
        QCOMPARE(p.info(untagged).colorSpace, QColorSpace(QColorSpace::SRgb));
    }
    void test_fullConvertsToTarget() {
        ImageProvider p(tmp.filePath("cache5"));
        QCOMPARE(p.info(adobe).colorSpace, QColorSpace(QColorSpace::AdobeRgb));
        QImage f = p.full(adobe, QColorSpace::SRgb, false);
        QCOMPARE(f.colorSpace(), QColorSpace(QColorSpace::SRgb));
        QColor px = f.pixelColor(3, 3);
        QVERIFY2(px.green() == 255 && px.red() == 0, qPrintable(px.name()));
        QImage f16 = p.full(adobe, QColorSpace::AdobeRgb, true);
        QCOMPARE(f16.depth(), 64);
    }
    void test_missingFile() {
        ImageProvider p(tmp.filePath("cache6"));
        QVERIFY(!p.info("/nope.jpg").exists);
        QVERIFY(p.proxy("/nope.jpg").isNull());
        QVERIFY(p.full("/nope.jpg", QColorSpace::SRgb, false).isNull());
    }
    void test_displayDefaultsToSrgbOrValid() {
        QVERIFY(displayColorSpace().isValid());
    }
};
QTEST_GUILESS_MAIN(TestImageSource)
#include "test_image_source.moc"
