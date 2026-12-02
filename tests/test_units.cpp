#include <QtTest>
#include "units.h"

static ni::SizePreset findPreset(const QString& id) {
    for (const auto& p : ni::sizePresets()) if (p.id == id) return p;
    qFatal("preset %s not found", qPrintable(id));
    return {};
}

class TestUnits : public QObject {
    Q_OBJECT
private slots:
    void test_mmPxRoundTrip() {
        QCOMPARE(qRound(ni::mmToPx(25.4, 300)), 300);
        QCOMPARE(ni::pxToMm(300, 300), 25.4);
        QVERIFY(qAbs(ni::ptToMm(72) - 25.4) < 1e-9);
    }
    void test_albumPresets() {
        auto p = findPreset("album-30x40-p");
        QCOMPARE(p.pageMm, QSizeF(300, 400));
        QVERIFY(p.spread);
        QCOMPARE(p.bleedMm, 3.0);
        QCOMPARE(findPreset("album-25x30-l").pageMm, QSizeF(300, 250));
        QCOMPARE(findPreset("album-25x30-p").pageMm, QSizeF(250, 300));
        QCOMPARE(findPreset("album-30x40-l").pageMm, QSizeF(400, 300));
        QCOMPARE(findPreset("album-25x35-p").pageMm, QSizeF(250, 350));  // the 25×35 book most VN labs print
        QCOMPARE(findPreset("album-25x35-l").pageMm, QSizeF(350, 250));
        QVERIFY(findPreset("album-25x35-p").spread);
    }
    void test_socialPresetPixels() {
        auto p = findPreset("social-4x5");
        QCOMPARE(qRound(ni::mmToPx(p.pageMm.width(), 300)), 1080);
        QCOMPARE(qRound(ni::mmToPx(p.pageMm.height(), 300)), 1350);
        QCOMPARE(p.bleedMm, 0.0);
        QCOMPARE(qRound(ni::mmToPx(findPreset("social-9x16").pageMm.height(), 300)), 1920);
        QCOMPARE(qRound(ni::mmToPx(findPreset("social-1x1").pageMm.width(), 300)), 1080);
        const auto t = findPreset("social-2x3");  // "ảnh truyền thông": tall 2:3 fanpage posts
        QCOMPARE(qRound(ni::mmToPx(t.pageMm.width(), 300)), 1080);
        QCOMPARE(qRound(ni::mmToPx(t.pageMm.height(), 300)), 1620);
    }
};
QTEST_GUILESS_MAIN(TestUnits)
#include "test_units.moc"
