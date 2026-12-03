#include <QtTest>
#include <QImageReader>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <tiffio.h>
#include "document.h"
#include "document_json.h"
#include "exporter.h"
#include "font_library.h"
#include "image_source.h"
#include "renderer.h"

using namespace ni;

class TestRenderExport : public QObject {
    Q_OBJECT
    QTemporaryDir tmp;
    FontLibrary fonts;
    QString blue, adobeImg;

    Document simpleDoc(QSizeF pageMm, double bleed = 0) {
        Document d;
        d.settings.kind = DocKind::Collage;
        d.settings.pageSizeMm = pageMm;
        d.settings.bleedMm = bleed;
        Page p;
        p.id = newId();
        d.pages.append(p);
        return d;
    }
    Element imageEl(const QString& path, QRectF r) {
        Element e;
        e.id = newId();
        e.kind = ElementKind::Image;
        e.rectMm = r;
        ImageElement ie;
        ie.path = path;
        e.data = ie;
        return e;
    }
    static QPoint mmPt(double xmm, double ymm, int dpi = 300) { return QPoint(int(xmm / 25.4 * dpi), int(ymm / 25.4 * dpi)); }

private slots:
    void initTestCase() {
        QCoreApplication::setOrganizationName("Namitaly");
        QCoreApplication::setApplicationName("NI Editor Test");
        QStandardPaths::setTestModeEnabled(true);
        QString err;
        QVERIFY(fonts.loadBundled(QString(NI_ASSETS_DIR) + "/fonts", &err));
        QImage b(1200, 1200, QImage::Format_RGB32);
        b.fill(Qt::blue);
        blue = tmp.filePath("blue.png");
        QVERIFY(b.save(blue));
        QImage a(600, 600, QImage::Format_RGB32);
        a.fill(QColor(100, 150, 100));
        a.setColorSpace(QColorSpace::AdobeRgb);
        adobeImg = tmp.filePath("adobe.png");
        QVERIFY(a.save(adobeImg));
    }
    void test_renderSizeAlbumWithBleed() {
        Document d = simpleDoc(QSizeF(300, 400), 3);
        d.settings.spread = true;
        RenderOptions o;
        QCOMPARE(renderSizePx(d, o), QSize(7157, 4795));
        o.includeBleed = false;
        QCOMPARE(renderSizePx(d, o), QSize(7087, 4724));
    }
    void test_imageFillsFrame() {
        Document d = simpleDoc(QSizeF(150, 150));
        d.pages[0].elements.append(imageEl(blue, QRectF(10, 10, 100, 100)));
        ImageProvider prov(tmp.filePath("c1"));
        RenderOptions o;
        o.dpi = 100;
        QImage img = renderPage(d, 0, prov, o);
        QColor c = img.pixelColor(mmPt(60, 60, 100));
        QVERIFY2(c.blue() > 240 && c.red() < 15, qPrintable(c.name()));
        QColor out = img.pixelColor(mmPt(8.5, 60, 100));
        QVERIFY2(out == QColor(Qt::white), qPrintable(out.name()));
    }
    void test_bleedOffsetsContent() {
        Document d = simpleDoc(QSizeF(100, 100), 3);
        d.pages[0].elements.append(imageEl(blue, QRectF(0, 0, 10, 10)));
        ImageProvider prov(tmp.filePath("c1b"));
        RenderOptions o;
        o.dpi = 254;  // 10 px per mm
        QImage img = renderPage(d, 0, prov, o);
        QCOMPARE(img.size(), QSize(1060, 1060));
        QCOMPARE(img.pixelColor(25, 25), QColor(Qt::white));  // inside bleed, outside frame
        QVERIFY(img.pixelColor(35, 35).blue() > 240);
    }
    void test_textRendersVietnamese() {
        Document d = simpleDoc(QSizeF(200, 100));
        Element e;
        e.id = newId();
        e.kind = ElementKind::Text;
        e.rectMm = QRectF(25, 35, 150, 30);
        TextElement t;
        t.text = QStringLiteral("Nguyễn Thị Ánh");
        t.style.family = "Allura";
        t.style.sizePt = 36;
        t.style.color = Qt::black;
        e.data = t;
        d.pages[0].elements.append(e);
        ImageProvider prov(tmp.filePath("c2"));
        RenderOptions o;
        o.dpi = 150;
        QImage img = renderPage(d, 0, prov, o);
        const double ppm = 150 / 25.4;
        QRectF allowed(QPointF((25 - 2) * ppm, (35 - 2) * ppm), QSizeF((150 + 4) * ppm, (30 + 4) * ppm));
        int inside = 0, outside = 0;
        for (int y = 0; y < img.height(); ++y)
            for (int x = 0; x < img.width(); ++x)
                if (qGray(img.pixel(x, y)) < 128) (allowed.contains(x, y) ? inside : outside)++;
        QVERIFY(inside > 200);
        QCOMPARE(outside, 0);
        if (qEnvironmentVariableIsSet("NI_DUMP")) {
            Document s = simpleDoc(QSizeF(200, 150));
            s.pages[0].background.kind = Background::Texture;
            s.pages[0].background.textureId = "paper-02";
            s.couple = {QStringLiteral("Ngọc Ánh"), QStringLiteral("Đức Huy"), "12.12.2026", ""};
            const QStringList fams{"Great Vibes", "Playfair Display", "Be Vietnam Pro", "Cormorant Garamond", "Pacifico"};
            for (int i = 0; i < fams.size(); ++i) {
                Element t2 = e;
                t2.id = newId();
                t2.rectMm = QRectF(10, 8 + i * 28, 180, 26);
                auto te = std::get<TextElement>(e.data);
                te.text = i == 0 ? QStringLiteral("{{bride}} & {{groom}}") : QStringLiteral("Trăm năm hạnh phúc — Ỷ ỡ ặ ự");
                te.style.family = fams[i];
                te.style.sizePt = 40;
                te.style.color = QColor("#8a6d3b");
                te.style.shadow = i == 4;
                te.style.outline = i == 2;
                te.style.uppercase = i == 3;
                te.style.letterSpacingPct = i == 3 ? 20 : 0;
                t2.data = te;
                s.pages[0].elements.append(t2);
            }
            renderPage(s, 0, prov, o).save(qEnvironmentVariable("NI_DUMP") + "/text.png");
        }
    }
    void test_letterSpacingKeepsMarksOnBase() {
        // The dot below "ặ" must move exactly as much as its letter when letter spacing is added.
        TextElement t;
        t.style.family = "Cormorant Garamond";
        t.style.sizePt = 72;
        t.style.align = Qt::AlignLeft;
        t.text = QStringLiteral("nặn");
        const QRectF box(0, 0, 4000, 400);
        auto dotCenterX = [&](double pct) {
            t.style.letterSpacingPct = pct;
            const auto polys = textPath(t, box, 10, {}).toSubpathPolygons();
            QRectF lowest;
            for (const auto& poly : polys)
                if (lowest.isNull() || poly.boundingRect().top() > lowest.top()) lowest = poly.boundingRect();
            return lowest.center().x();
        };
        const double px = qRound(ptToMm(72) * 10);
        const double d0 = dotCenterX(0), d1 = dotCenterX(60);
        QVERIFY2(qAbs(d1 - (d0 + 0.6 * px)) < 2.0, qPrintable(QString("dot moved %1, letter moved %2").arg(d1 - d0).arg(0.6 * px)));
    }
    void test_fitToBoxShrinksLongText() {
        TextElement t;
        t.text = QStringLiteral("{{bride}} & {{groom}}");
        t.style.family = "Allura";
        t.style.sizePt = 60;
        CoupleInfo c{QStringLiteral("Nguyễn Thị Ngọc Ánh"), QStringLiteral("Trần Hoàng Đức Huy"), "", ""};
        const QRectF box(0, 0, 600, 120);  // px, at 10 px/mm
        const QRectF loose = textPath(t, box, 10, c).boundingRect();
        QVERIFY(loose.height() > box.height());  // overflows without fitting
        t.style.fitToBox = true;
        const QRectF fitted = textPath(t, box, 10, c).boundingRect();
        QVERIFY2(fitted.height() <= box.height() + 1 && fitted.width() <= box.width() + 1,
                 qPrintable(QString("%1x%2").arg(fitted.width()).arg(fitted.height())));
        // Short text that already fits keeps its size. Evaluate the two sides in a fixed order: inside one QCOMPARE
        // the compiler may run the lambda first (GCC does), which made this check vacuous on Linux.
        t.text = "Lan";
        const QRectF roomy(0, 0, 600, 240);
        t.style.fitToBox = false;
        const double looseH = textPath(t, roomy, 10, c).boundingRect().height();
        QVERIFY(looseH < roomy.height());
        t.style.fitToBox = true;
        const double fittedH = textPath(t, roomy, 10, c).boundingRect().height();
        QCOMPARE(fittedH, looseH);
    }
    void test_fitToBoxPrefersOneLine() {
        TextElement t;
        t.text = QStringLiteral("Ngọc Ánh & Đức Huy");
        t.style.family = "Allura";
        t.style.sizePt = 60;  // 212 px at 10 px/mm
        t.style.fitToBox = true;
        const int px = qRound(ptToMm(60) * 10);
        const double oneLineW = textPath(t, QRectF(0, 0, 100000, 1000), 10, {}).boundingRect().width();
        const QRectF box(0, 0, oneLineW * 0.85, px * 3.0);  // two wrapped lines would fit the height
        const QRectF r = textPath(t, box, 10, {}).boundingRect();
        QVERIFY2(r.height() < px * 1.4, qPrintable(QString("height %1 vs font %2").arg(r.height()).arg(px)));
        QVERIFY(r.width() <= box.width() + 1);
    }
    void test_hiddenElementSkipped() {
        Document d = simpleDoc(QSizeF(100, 100));
        Element e = imageEl(blue, QRectF(0, 0, 100, 100));
        e.hidden = true;
        d.pages[0].elements.append(e);
        ImageProvider prov(tmp.filePath("c3"));
        RenderOptions o;
        o.dpi = 50;
        QCOMPARE(renderPage(d, 0, prov, o).pixelColor(50, 50), QColor(Qt::white));
    }
    void test_exportJpegEmbedsProfile() {
        Document d = simpleDoc(QSizeF(50, 40));
        d.pages[0].elements.append(imageEl(blue, QRectF(0, 0, 50, 40)));
        ImageProvider prov(tmp.filePath("c4"));
        ExportSettings s = defaultExportSettings(DocKind::Collage);
        QCOMPARE(s.color, ColorTarget::AdobeRgb);
        s.outputDir = tmp.filePath("out-jpg");
        auto r = exportDocument(d, s, prov, fonts, {});
        QVERIFY2(r.ok, qPrintable(r.error));
        QCOMPARE(r.files.size(), 1);
        QImageReader rd(r.files.first());
        QImage im = rd.read();
        QCOMPARE(im.colorSpace(), QColorSpace(QColorSpace::AdobeRgb));
        QCOMPARE(im.size(), renderSizePx(d, RenderOptions{}));
        QVERIFY(qAbs(im.dotsPerMeterX() - 11811) <= 1);
    }
    void test_exportTiff16() {
        Document d = simpleDoc(QSizeF(30, 20));
        d.pages[0].elements.append(imageEl(adobeImg, QRectF(0, 0, 30, 20)));
        ImageProvider prov(tmp.filePath("c5"));
        ExportSettings s;
        s.format = ExportFormat::Tiff16;
        s.outputDir = tmp.filePath("out-tif");
        auto r = exportDocument(d, s, prov, fonts, {});
        QVERIFY2(r.ok, qPrintable(r.error));
        TIFF* t = TIFFOpen(r.files.first().toLocal8Bit().constData(), "r");
        QVERIFY(t);
        uint16_t bps = 0;
        TIFFGetField(t, TIFFTAG_BITSPERSAMPLE, &bps);
        QCOMPARE(int(bps), 16);
        uint32_t iccLen = 0;
        void* icc = nullptr;
        QVERIFY(TIFFGetField(t, TIFFTAG_ICCPROFILE, &iccLen, &icc));
        QVERIFY(iccLen > 100);
        TIFFClose(t);
    }
    void test_exportPdfPages() {
        Document d = simpleDoc(QSizeF(250, 300), 3);
        d.settings.kind = DocKind::Album;
        d.pages.append(d.pages[0]);
        d.pages.append(d.pages[0]);
        d.pages[1].elements.append(imageEl(blue, QRectF(10, 10, 100, 100)));
        ImageProvider prov(tmp.filePath("c6"));
        ExportSettings s;
        s.format = ExportFormat::Pdf;
        s.outputDir = tmp.filePath("out-pdf");
        auto r = exportDocument(d, s, prov, fonts, {});
        QVERIFY2(r.ok, qPrintable(r.error));
        QCOMPARE(r.files.size(), 1);
        QFile f(r.files.first());
        QVERIFY(f.open(QIODevice::ReadOnly));
        QByteArray data = f.readAll();
        QVERIFY(data.startsWith("%PDF"));
        QVERIFY(data.contains("/Count 3"));
    }
    void test_adobeRgbSourceConvertedToSrgb() {
        Document d = simpleDoc(QSizeF(20, 20));
        d.pages[0].elements.append(imageEl(adobeImg, QRectF(0, 0, 20, 20)));
        ImageProvider prov(tmp.filePath("c7"));
        ExportSettings s;
        s.color = ColorTarget::SRgb;
        s.jpegQuality = 100;
        s.outputDir = tmp.filePath("out-srgb");
        auto r = exportDocument(d, s, prov, fonts, {});
        QVERIFY2(r.ok, qPrintable(r.error));
        QImage im(r.files.first());
        QCOMPARE(im.colorSpace(), QColorSpace(QColorSpace::SRgb));
        QColor expected = QColorSpace(QColorSpace::AdobeRgb).transformationToColorSpace(QColorSpace::SRgb).map(QColor(100, 150, 100));
        QColor got = im.pixelColor(im.width() / 2, im.height() / 2);
        QVERIFY2(qAbs(got.red() - expected.red()) <= 3 && qAbs(got.green() - expected.green()) <= 3 && qAbs(got.blue() - expected.blue()) <= 3,
                 qPrintable(got.name() + " vs " + expected.name()));
    }
    void test_exportRefusesMissingImages() {
        Document d = simpleDoc(QSizeF(20, 20));
        d.pages[0].elements.append(imageEl(tmp.filePath("gone.jpg"), QRectF(0, 0, 20, 20)));
        ImageProvider prov(tmp.filePath("c8"));
        ExportSettings s;
        s.outputDir = tmp.filePath("out-missing");
        auto r = exportDocument(d, s, prov, fonts, {});
        QVERIFY(!r.ok);
        QCOMPARE(r.missingImages, QStringList{tmp.filePath("gone.jpg")});
        QVERIFY(r.error.startsWith(QStringLiteral("Không tìm thấy ảnh gốc, hãy liên kết lại trước khi xuất:")));
        QVERIFY(!QDir(s.outputDir).exists() || QDir(s.outputDir).entryList(QDir::Files).isEmpty());
    }
    void test_neverOverwrites() {
        Document d = simpleDoc(QSizeF(20, 20));
        d.filePath = tmp.filePath("wedding.nidesign");
        ImageProvider prov(tmp.filePath("c9"));
        ExportSettings s;
        s.outputDir = tmp.filePath("out-twice");
        auto r1 = exportDocument(d, s, prov, fonts, {});
        QVERIFY(r1.ok);
        QCOMPARE(QFileInfo(r1.files.first()).fileName(), QStringLiteral("wedding_01.jpg"));
        const auto mtime = QFileInfo(r1.files.first()).lastModified();
        QTest::qWait(20);
        auto r2 = exportDocument(d, s, prov, fonts, {});
        QVERIFY(r2.ok);
        QCOMPARE(QFileInfo(r2.files.first()).fileName(), QStringLiteral("wedding_01_1.jpg"));
        QCOMPARE(QFileInfo(r1.files.first()).lastModified(), mtime);
    }
    void test_socialScale2() {
        Document d = simpleDoc(QSizeF(pxToMm(1080, 300), pxToMm(1350, 300)));
        d.settings.kind = DocKind::Social;
        ImageProvider prov(tmp.filePath("c10"));
        ExportSettings s = defaultExportSettings(DocKind::Social);
        QCOMPARE(s.color, ColorTarget::SRgb);
        QVERIFY(!s.includeBleed);
        s.scale = 2;
        s.outputDir = tmp.filePath("out-social");
        auto r = exportDocument(d, s, prov, fonts, {});
        QVERIFY(r.ok);
        QCOMPARE(QImage(r.files.first()).size(), QSize(2160, 2700));
    }
    void test_expandName() {
        Document d = simpleDoc(QSizeF(20, 20));
        d.filePath = "/x/wedding.nidesign";
        QCOMPARE(expandName("{name}_{page:02}", d, 2), QStringLiteral("wedding_03"));
        d.couple.bride = "Lan";
        d.couple.groom = "Minh/Anh";
        QCOMPARE(expandName("{bride}-{groom}-{page}", d, 0), QStringLiteral("Lan-Minh_Anh-1"));
    }
    void test_cancelStopsExport() {
        Document d = simpleDoc(QSizeF(20, 20));
        d.pages.append(d.pages[0]);
        ImageProvider prov(tmp.filePath("c11"));
        ExportSettings s;
        s.outputDir = tmp.filePath("out-cancel");
        auto r = exportDocument(d, s, prov, fonts, [](int, int) { return false; });
        QVERIFY(!r.ok);
        QVERIFY(r.files.size() <= 1);
    }
    void test_exportManyDesigns() {
        // two designs of different kinds, one broken file: each exports with its own kind's defaults
        Document album = simpleDoc(QSizeF(30, 20), 3);
        album.settings.kind = DocKind::Album;
        album.pages.append(album.pages[0]);
        album.pages[0].elements << imageEl(blue, QRectF(0, 0, 30, 20));
        Document social = simpleDoc(QSizeF(20, 25));
        social.settings.kind = DocKind::Social;
        const QString fa = tmp.filePath("many/album-lan.nidesign"), fs = tmp.filePath("many/post-lan.nidesign");
        QDir().mkpath(tmp.filePath("many"));
        QString err;
        QVERIFY(saveDocument(album, fa, &err));
        QVERIFY(saveDocument(social, fs, &err));
        const QString broken = tmp.filePath("many/broken.nidesign");
        QFile b(broken);
        QVERIFY(b.open(QIODevice::WriteOnly));
        b.write("not json");
        b.close();
        ImageProvider prov(tmp.filePath("c12"));
        QList<int> seen;
        const auto items = exportDesigns({fa, fs, broken}, tmp.filePath("many-out"), std::nullopt, prov, fonts,
                                         [&](int d, int t) { seen << d * 100 / std::max(1, t); return true; });
        QCOMPARE(items.size(), 3);
        QVERIFY(items[0].ok);
        QCOMPARE(items[0].files.size(), 2);
        QVERIFY(QFileInfo(items[0].files[0]).fileName().startsWith("album-lan_01"));
        QVERIFY(items[1].ok);
        QCOMPARE(items[1].files.size(), 1);
        QImageReader social1(items[1].files[0]);
        QCOMPARE(social1.read().colorSpace(), QColorSpace(QColorSpace::SRgb));  // social keeps its sRGB default
        QVERIFY(!items[2].ok);
        QVERIFY(!items[2].error.isEmpty());
        QVERIFY(!seen.isEmpty() && seen.last() == 100);

        const auto png = exportDesigns({fs}, tmp.filePath("many-png"), ExportFormat::Png, prov, fonts, {});
        QVERIFY(png[0].ok && png[0].files[0].endsWith(".png"));
        const auto stop = exportDesigns({fa, fs}, tmp.filePath("many-stop"), std::nullopt, prov, fonts, [](int, int) { return false; });
        QVERIFY(!stop[0].ok);
        QVERIFY(!stop[1].ok && stop[1].files.isEmpty());  // nothing after a cancel
    }
};
QTEST_MAIN(TestRenderExport)
#include "test_render_export.moc"
