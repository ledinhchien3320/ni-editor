#include <QtTest>
#include <QStandardPaths>
#include <QTemporaryDir>
#include "canvas_view.h"
#include "crop.h"
#include "crop_tool.h"
#include "document_model.h"
#include "font_library.h"

using namespace ni;

class TestUiCrop : public QObject {
    Q_OBJECT
    QTemporaryDir tmp;
    FontLibrary fonts;
    QString photo;  // 3000 x 2000

    Document doc(DocKind kind = DocKind::Collage) {
        Document d;
        d.settings.kind = kind;
        d.settings.pageSizeMm = QSizeF(300, 200);
        Page p;
        p.id = newId();
        Element f;
        f.id = kind == DocKind::PhotoDecor ? "base" : "f";
        f.kind = ElementKind::Image;
        f.rectMm = kind == DocKind::PhotoDecor ? QRectF(0, 0, 300, 200) : QRectF(50, 50, 100, 100);
        ImageElement ie;
        ie.path = photo;
        ie.crop.scale = 1.5;
        f.data = ie;
        p.elements << f;
        if (kind == DocKind::PhotoDecor) {
            Element t;
            t.id = "t";
            t.kind = ElementKind::Text;
            t.rectMm = QRectF(200, 150, 50, 20);
            t.data = TextElement{"Lan", {}};
            p.elements << t;
        }
        d.pages << p;
        return d;
    }
    const Element& el(DocumentModel& m, const QString& id) {
        for (const auto& e : m.doc().pages[0].elements) if (e.id == id) return e;
        qFatal("missing");
        return m.doc().pages[0].elements[0];
    }
private slots:
    void initTestCase() {
        QStandardPaths::setTestModeEnabled(true);
        QString err;
        fonts.loadBundled(QString(NI_ASSETS_DIR) + "/fonts", &err);
        QImage img(3000, 2000, QImage::Format_RGB32);
        img.fill(Qt::darkGreen);
        photo = tmp.filePath("p.png");
        img.save(photo);
    }
    void test_doubleClickEntersCropMode() {
        DocumentModel m(doc());
        ImageProvider prov(tmp.filePath("c1"));
        CanvasView v(&m, &prov, &fonts);
        v.resize(1000, 800);
        v.show();
        QVERIFY(QTest::qWaitForWindowExposed(&v));
        v.setPage(0);
        v.zoomToFit();
        QTest::mouseDClick(v.viewport(), Qt::LeftButton, {}, v.mapFromScene(QPointF(100, 100)));
        QVERIFY(v.cropMode());
        QCOMPARE(v.cropElementId(), QStringLiteral("f"));
        QTest::keyClick(&v, Qt::Key_Escape);
        QVERIFY(!v.cropMode());
    }
    void test_panInCropModeChangesCenterOnly() {
        DocumentModel m(doc());
        ImageProvider prov(tmp.filePath("c2"));
        CanvasView v(&m, &prov, &fonts);
        v.resize(1000, 800);
        v.show();
        QVERIFY(QTest::qWaitForWindowExposed(&v));
        v.setPage(0);
        v.zoomToFit();
        v.enterCropMode("f");
        const QPoint a = v.mapFromScene(QPointF(100, 100)), b = v.mapFromScene(QPointF(115, 100));
        QTest::mousePress(v.viewport(), Qt::LeftButton, {}, a);
        for (int i = 1; i <= 5; ++i) QTest::mouseMove(v.viewport(), a + (b - a) * i / 5);
        QTest::mouseRelease(v.viewport(), Qt::LeftButton, {}, b);
        const auto& e = el(m, "f");
        QCOMPARE(e.rectMm, QRectF(50, 50, 100, 100));
        const auto& c = std::get<ImageElement>(e.data).crop;
        QVERIFY2(c.center.x() < 0.5, qPrintable(QString::number(c.center.x())));  // dragging right reveals the left side
        QVERIFY(c.userAdjusted);
        const QPolygonF poly = visibleSourcePolygon(c, QSize(3000, 2000), e.rectMm.size());
        QVERIFY(QRectF(-0.5, -0.5, 3001, 2001).contains(poly.boundingRect()));
        QCOMPARE(m.undoStack()->count(), 1);  // whole gesture is one undo step
    }
    void test_dialogRatio45() {
        DocumentModel m(doc());
        ImageProvider prov(tmp.filePath("c3"));
        const Element& e = el(m, "f");
        CropToolDialog dlg(std::get<ImageElement>(e.data), e.rectMm.size(), &prov);
        dlg.setRatioPreset(CropToolDialog::Ratio4x5);
        QVERIFY(qAbs(dlg.resultFrameMm().width() / dlg.resultFrameMm().height() - 0.8) < 0.001);
        QVERIFY(qAbs(dlg.resultFrameMm().width() * dlg.resultFrameMm().height() - 10000) < 100);
        dlg.setRatioPreset(CropToolDialog::RatioFrame);
        QCOMPARE(dlg.resultFrameMm(), QSizeF(100, 100));
    }
    void test_dialogFlipAndStraighten() {
        DocumentModel m(doc());
        ImageProvider prov(tmp.filePath("c4"));
        const Element& e = el(m, "f");
        CropToolDialog dlg(std::get<ImageElement>(e.data), e.rectMm.size(), &prov);
        dlg.setFlip(true, false);
        dlg.setStraighten(5);
        QVERIFY(dlg.resultCrop().flipH);
        QCOMPARE(dlg.resultCrop().rotationDeg, 5.0);
        applyCropTool(m, 0, "f", dlg, prov, DocKind::Collage);
        QVERIFY(std::get<ImageElement>(el(m, "f").data).crop.flipH);
        QCOMPARE(el(m, "f").rectMm.center(), QPointF(100, 100));
    }
    void test_photoDecorCropResizesPage() {
        DocumentModel m(doc(DocKind::PhotoDecor));
        ImageProvider prov(tmp.filePath("c5"));
        const Element& e = el(m, "base");
        CropToolDialog dlg(std::get<ImageElement>(e.data), e.rectMm.size(), &prov);
        dlg.setRatioPreset(CropToolDialog::Ratio1x1);
        applyCropTool(m, 0, "base", dlg, prov, DocKind::PhotoDecor);
        const QSizeF ps = m.doc().settings.pageSizeMm;
        QVERIFY2(qAbs(ps.width() - ps.height()) < 0.01, qPrintable(QString("%1x%2").arg(ps.width()).arg(ps.height())));
        QCOMPARE(el(m, "base").rectMm, QRectF(QPointF(0, 0), ps));
        QVERIFY(QRectF(QPointF(0, 0), ps).intersects(el(m, "t").rectMm));
        m.undoStack()->undo();
        QCOMPARE(m.doc().settings.pageSizeMm, QSizeF(300, 200));
    }
};
QTEST_MAIN(TestUiCrop)
#include "test_ui_crop.moc"
