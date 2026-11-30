#include <QtTest>
#include <QJsonArray>
#include <QPainter>
#include <QStandardPaths>
#include <QTemporaryDir>
#include "crop.h"
#include "document_json.h"
#include "exporter.h"
#include "font_library.h"
#include "image_source.h"
#include "renderer.h"
#include "tiff_writer.h"

using namespace ni;

class TestReviewFixes : public QObject {
    Q_OBJECT
    QTemporaryDir tmp;
    FontLibrary fonts;
    Document page(QSizeF s) {
        Document d;
        d.settings.pageSizeMm = s;
        d.pages << Page{newId(), {}, {}};
        return d;
    }
    Element img(const QString& p, QRectF r) {
        Element e;
        e.id = newId();
        e.kind = ElementKind::Image;
        e.rectMm = r;
        e.data = ImageElement{p, {}, 0, 0, Qt::white};
        return e;
    }
private slots:
    void initTestCase() {
        QCoreApplication::setOrganizationName("Namitaly");
        QCoreApplication::setApplicationName("NI Editor Test");
        QStandardPaths::setTestModeEnabled(true);
        QString err;
        QVERIFY(fonts.loadBundled(QString(NI_ASSETS_DIR) + "/fonts", &err));
    }
    // Critical 2
    void test_transparentProxySurvivesDiskCache() {
        QImage logo(200, 100, QImage::Format_ARGB32);
        logo.fill(Qt::transparent);
        QPainter(&logo).fillRect(50, 25, 100, 50, Qt::red);
        const QString p = tmp.filePath("logo.png");
        logo.save(p);
        const QString cache = tmp.filePath("cache-alpha");
        { ImageProvider a(cache); QCOMPARE(qAlpha(a.proxy(p).pixel(5, 5)), 0); }
        ImageProvider b(cache);
        QImage again = b.proxy(p);
        QVERIFY(again.hasAlphaChannel());
        QCOMPARE(qAlpha(again.pixel(5, 5)), 0);
    }
    // Important 4
    void test_exportRefusesUnreadableImages() {
        const QString bad = tmp.filePath("bad.jpg");
        QFile f(bad);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("this is not a jpeg at all");
        f.close();
        Document d = page(QSizeF(20, 20));
        d.pages[0].elements << img(bad, QRectF(0, 0, 20, 20));
        ImageProvider prov(tmp.filePath("c-bad"));
        ExportSettings s;
        s.outputDir = tmp.filePath("out-bad");
        auto r = exportDocument(d, s, prov, fonts, {});
        QVERIFY(!r.ok);
        QVERIFY(r.error.contains(bad));
        QVERIFY(!QDir(s.outputDir).exists() || QDir(s.outputDir).entryList(QDir::Files).isEmpty());
    }
    // Important 5
    void test_pdfAlwaysSrgb() {
        Document d = page(QSizeF(20, 20));
        ImageProvider prov(tmp.filePath("c-pdf"));
        ExportSettings s;
        s.format = ExportFormat::Pdf;
        s.color = ColorTarget::AdobeRgb;
        QCOMPARE(resolveColorTarget(s, d, 0, prov), QColorSpace(QColorSpace::SRgb));
        s.format = ExportFormat::Jpeg;
        QCOMPARE(resolveColorTarget(s, d, 0, prov), QColorSpace(QColorSpace::AdobeRgb));
    }
    // Important 6 (fails only on Windows before the fix; pinned here for CI)
    void test_tiffVietnamesePath() {
        QImage im(10, 10, QImage::Format_RGB32);
        im.fill(Qt::red);
        QDir().mkpath(tmp.filePath(QStringLiteral("Ảnh cưới Ngọc Ánh")));
        QString err;
        QVERIFY2(writeTiff(im, {}, 300, tmp.filePath(QStringLiteral("Ảnh cưới Ngọc Ánh/Trang đôi 01.tif")), &err), qPrintable(err));
        QVERIFY(QFile::exists(tmp.filePath(QStringLiteral("Ảnh cưới Ngọc Ánh/Trang đôi 01.tif"))));
    }
    // Important 10
    void test_logoColorConvertedInExport() {
        QImage logo(100, 100, QImage::Format_ARGB32);
        logo.fill(Qt::red);
        const QString p = tmp.filePath("redlogo.png");
        logo.save(p);
        Document d = page(QSizeF(50, 50));
        d.logo = {true, p, QPointF(0.5, 0.5), 40, 1.0};
        ImageProvider prov(tmp.filePath("c-logo"));
        RenderOptions o;
        o.dpi = 100;
        o.target = QColorSpace::AdobeRgb;
        QImage out = renderPage(d, 0, prov, o);
        const QColor c = out.pixelColor(out.width() / 2, out.height() / 2);
        const QColor expected = QColorSpace(QColorSpace::SRgb).transformationToColorSpace(QColorSpace::AdobeRgb).map(QColor(Qt::red));
        QVERIFY2(qAbs(c.red() - expected.red()) <= 3, qPrintable(c.name() + " vs " + expected.name()));
    }
    // Important 12
    void test_textLayoutIndependentOfResolution() {
        int mismatches = 0, cases = 0;
        QString example;
        for (const QString fam : {"Playfair Display", "Great Vibes", "Montserrat", "Cormorant Garamond"})
            for (double w : {60.0, 90.0, 131.0})
                for (double size : {24.0, 32.0, 40.0, 56.0}) {
                    TextElement t;
                    t.text = QStringLiteral("Ngày chung đôi của chúng mình");
                    t.style.family = fam;
                    t.style.sizePt = size;
                    t.style.fitToBox = true;
                    const QSizeF boxMm(w, 20);
                    auto norm = [&](double ppm) {
                        const QRectF r = textPath(t, QRectF(QPointF(0, 0), boxMm * ppm), ppm, {}).boundingRect();
                        return QSizeF(r.width() / ppm, r.height() / ppm);
                    };
                    const QSizeF a = norm(10), b = norm(300 / 25.4);
                    ++cases;
                    if (qAbs(b.height() - a.height()) > a.height() * 0.02 || qAbs(b.width() - a.width()) > a.width() * 0.02) {
                        ++mismatches;
                        example = QString("%1 %2pt %3mm: %4x%5 vs %6x%7").arg(fam).arg(size).arg(w).arg(a.width()).arg(a.height()).arg(b.width()).arg(b.height());
                    }
                }
        QVERIFY2(mismatches == 0, qPrintable(QString("%1/%2 differ, e.g. %3").arg(mismatches).arg(cases).arg(example)));
    }
    // re-graded minor (crash): a design file with no pages
    void test_loadGuaranteesAPage() {
        QString err;
        auto d = fromJson(QJsonObject{{"format", "nidesign"}, {"version", 1}, {"settings", QJsonObject{{"pageSize", QJsonArray{100, 100}}}},
                                      {"pages", QJsonArray{}}}, &err);
        QVERIFY(d);
        QCOMPARE(d->pages.size(), 1);
    }
};
QTEST_MAIN(TestReviewFixes)
#include "test_review_fixes.moc"
