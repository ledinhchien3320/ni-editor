#include <QtTest>
#include <QImage>
#include <QSignalSpy>
#include <QTemporaryDir>
#include "document_model.h"
#include "font_library.h"
#include "photo_tray.h"

using namespace ni;

class TestPhotoTray : public QObject {
    Q_OBJECT
    QTemporaryDir tmp;
    FontLibrary fonts;

    QString makePhoto(const QString& rel, QSize size = {600, 400}) {
        const QString p = tmp.filePath(rel);
        QDir().mkpath(QFileInfo(p).absolutePath());
        QImage img(size, QImage::Format_RGB32);
        img.fill(QColor(120, 140, 160));
        img.save(p);
        return p;
    }
    static Element textPart(const QString& id, QRectF r, double pt, const QString& group) {
        Element e;
        e.id = id;
        e.kind = ElementKind::Text;
        e.rectMm = r;
        TextStyle st;
        st.sizePt = pt;
        e.data = TextElement{"GLOW HOUSE", st};
        e.groupId = group;
        return e;
    }

private slots:
    void initTestCase() { QVERIFY(fonts.loadBundled(QString(NI_ASSETS_DIR) + "/fonts", nullptr)); }

    void test_pathsLiveInNamitalyDecorFolder() {
        const QString dir = QFileInfo(tmp.filePath("Lan Minh/IMG_0012.JPG")).absolutePath();  // drive letter on Windows
        const TrayPaths p = trayPaths(dir + "/IMG_0012.JPG");
        QCOMPARE(p.folder, dir + "/Namitaly Decor");
        QCOMPARE(p.exportFile, dir + "/Namitaly Decor/IMG_0012_decor.jpg");
        QCOMPARE(p.designFile, dir + "/Namitaly Decor/IMG_0012_decor.nidesign");
    }
    void test_collectPhotosFromFilesAndFolders() {
        const QString a = makePhoto("shoot/IMG_2.jpg"), b = makePhoto("shoot/IMG_10.png");
        makePhoto("shoot/Namitaly Decor/IMG_2_decor.jpg");  // our own output is never re-imported
        QFile txt(tmp.filePath("shoot/notes.txt"));
        QVERIFY(txt.open(QIODevice::WriteOnly));
        const QString c = makePhoto("single/DSC_1.jpeg");
        const QStringList got = collectPhotos({tmp.filePath("shoot"), c, c});
        QCOMPARE(got, QStringList({a, b, c}));  // natural order (2 before 10), no duplicates
    }
    void test_statusFollowsDesignAndExport() {
        const QString ph = makePhoto("st/IMG_1.jpg");
        QCOMPARE(trayStatus(ph), TrayStatus::New);
        const TrayPaths p = trayPaths(ph);
        QDir().mkpath(p.folder);
        QFile d(p.designFile);
        QVERIFY(d.open(QIODevice::WriteOnly));
        d.write("{}");
        d.close();
        QCOMPARE(trayStatus(ph), TrayStatus::InProgress);
        QFile e(p.exportFile);
        QVERIFY(e.open(QIODevice::WriteOnly));
        e.write("x");
        e.close();
        QCOMPARE(trayStatus(ph), TrayStatus::Done);
    }
    void test_photoDocumentFillsPageWithPhoto() {
        const QString ph = makePhoto("doc/IMG_3.jpg", {400, 600});
        const Document d = photoDecorDocument(ph);
        QCOMPARE(d.settings.kind, DocKind::PhotoDecor);
        QVERIFY(std::abs(d.settings.pageSizeMm.width() / d.settings.pageSizeMm.height() - 400.0 / 600.0) < 1e-6);
        QCOMPARE(d.pages.size(), 1);
        QCOMPARE(d.pages[0].elements.size(), 1);
        QCOMPARE(std::get<ImageElement>(d.pages[0].elements[0].data).path, ph);
        QCOMPARE(d.pages[0].elements[0].rectMm, QRectF(QPointF(0, 0), d.settings.pageSizeMm));
    }
    void test_syncCopiesDecorByRelativePosition() {
        Document src = photoDecorDocument(makePhoto("sync/a.jpg", {600, 400}));   // landscape
        Document dst = photoDecorDocument(makePhoto("sync/b.jpg", {400, 600}));   // portrait
        const QSizeF s = src.settings.pageSizeMm, t = dst.settings.pageSizeMm;
        src.pages[0].elements << textPart("t1", QRectF(s.width() * 0.4, s.height() * 0.7, s.width() * 0.2, s.height() * 0.1), 30, "g");
        src.pages[0].elements << textPart("t2", QRectF(s.width() * 0.45, s.height() * 0.82, s.width() * 0.1, s.height() * 0.04), 10, "g");
        dst.pages[0].elements << textPart("old", QRectF(1, 1, 5, 5), 8, "");
        const Document out = syncDecor(src, dst);
        const auto& els = out.pages[0].elements;
        QCOMPARE(els.size(), 3);  // base photo + two synced parts; the old decor is replaced
        QCOMPARE(std::get<ImageElement>(els[0].data).path, std::get<ImageElement>(dst.pages[0].elements[0].data).path);
        const double k = std::min(t.width(), t.height()) / std::min(s.width(), s.height());
        QVERIFY(std::abs(std::get<TextElement>(els[1].data).style.sizePt - 30 * k) < 1e-6);
        QVERIFY(std::abs(els[1].rectMm.center().x() / t.width() - 0.5) < 1e-6);   // same relative centre
        QVERIFY(std::abs(els[1].rectMm.center().y() / t.height() - 0.75) < 1e-6);
        QVERIFY(!els[1].groupId.isEmpty() && els[1].groupId == els[2].groupId && els[1].groupId != "g");
        QVERIFY(els[1].id != "t1");
    }
    void test_quickPresetsScaleToTargetLongEdge() {
        const QString photo = makePhoto("q/a.jpg", {6000, 4000});
        Document d = photoDecorDocument(photo);
        const double longPx = d.settings.pageSizeMm.width() / 25.4 * d.settings.dpi;
        const ExportSettings ig = quickExportSettings(QuickPreset::Instagram, d, tmp.filePath("out"));
        QCOMPARE(qRound(longPx * ig.scale), 1350);
        QCOMPARE(ig.color, ColorTarget::SRgb);
        QVERIFY(!ig.includeBleed);
        QCOMPARE(ig.outputDir, tmp.filePath("out"));
        QVERIFY(ig.namePattern.endsWith("_instagram"));
        QCOMPARE(qRound(longPx * quickExportSettings(QuickPreset::Story, d, "x").scale), 1920);
        QCOMPARE(qRound(longPx * quickExportSettings(QuickPreset::Facebook, d, "x").scale), 2048);
        QCOMPARE(quickExportSettings(QuickPreset::Original, d, "x").scale, 1.0);
        QCOMPARE(quickExportSettings(QuickPreset::Print, d, "x").color, ColorTarget::AdobeRgb);
        // never upscale a small page
        Document small = photoDecorDocument(makePhoto("q/s.jpg", {800, 600}));
        QCOMPARE(quickExportSettings(QuickPreset::Facebook, small, "x").scale, 1.0);
    }
    void test_queueExportsWithGivenSettings() {
        const QString photo = makePhoto("q2/b.jpg", {3000, 2000});
        ImageProvider prov(tmp.filePath("cache2"));
        ExportQueue q(&prov, &fonts);
        QSignalSpy spy(&q, &ExportQueue::finished);
        q.enqueue(QStringLiteral("quick:ig"), photoDecorDocument(photo), quickExportSettings(QuickPreset::Instagram, photoDecorDocument(photo), tmp.filePath("q2out")));
        QVERIFY(spy.wait(20000));
        QCOMPARE(spy.first().at(0).toString(), QStringLiteral("quick:ig"));
        QVERIFY(spy.first().at(1).toBool());
        const QStringList files = QDir(tmp.filePath("q2out")).entryList(QDir::Files);
        QCOMPARE(files.size(), 1);
        QCOMPARE(QImage(tmp.filePath("q2out/") + files.first()).width(), 1350);
    }
    void test_backgroundExportWritesDecorJpg() {
        const QString ph = makePhoto("exp/IMG_7.jpg");
        Document d = photoDecorDocument(ph);
        ImageProvider prov(tmp.filePath("cache"));
        ExportQueue q(&prov, &fonts);
        QSignalSpy done(&q, &ExportQueue::finished);
        q.enqueue(ph, d);
        q.enqueue(ph, d);  // saving twice overwrites the same file instead of numbering copies
        QVERIFY(done.wait(15000) || done.count() >= 1);
        while (done.count() < 2) QVERIFY(done.wait(15000));
        QCOMPARE(done.at(1).at(0).toString(), ph);
        QVERIFY2(done.at(1).at(1).toBool(), qPrintable(done.at(1).at(2).toString()));
        const TrayPaths p = trayPaths(ph);
        QVERIFY(QFile::exists(p.exportFile));
        QCOMPARE(QDir(p.folder).entryList({"*.jpg"}).size(), 1);
        QCOMPARE(QImage(p.exportFile).size(), QSize(600, 400));
        QCOMPARE(q.pending(), 0);
    }
};

QTEST_MAIN(TestPhotoTray)
#include "test_photo_tray.moc"
