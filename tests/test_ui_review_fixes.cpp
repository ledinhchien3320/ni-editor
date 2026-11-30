#include <QtTest>
#include <QComboBox>
#include <QPlainTextEdit>
#include <QStandardPaths>
#include <QTemporaryDir>
#include "canvas_items.h"
#include "canvas_view.h"
#include "crop.h"
#include "crop_tool.h"
#include "dialogs.h"
#include "document_model.h"
#include "font_library.h"
#include "main_window.h"
#include "page_strip.h"
#include "properties_panel.h"

using namespace ni;

class TestUiReviewFixes : public QObject {
    Q_OBJECT
    QTemporaryDir tmp;
    FontLibrary fonts;
    QString photo, logo;

    Document doc() {
        Document d;
        d.settings.pageSizeMm = QSizeF(200, 150);
        for (int pi = 0; pi < 3; ++pi) {
            Page p;
            p.id = QString("p%1").arg(pi);
            Element a;
            a.id = "a";
            a.kind = ElementKind::Text;
            a.rectMm = QRectF(20, 20, 120, 30);
            TextElement te;
            te.text = "Lan";
            te.style.family = "Allura";
            te.style.sizePt = 30;
            te.style.shadow = true;
            a.data = te;
            Element b;
            b.id = "b";
            b.kind = ElementKind::Image;
            b.rectMm = QRectF(20, 70, 80, 60);
            b.data = ImageElement{photo, {}, 0, 0, Qt::white};
            p.elements << a << b;
            d.pages << p;
        }
        return d;
    }
private slots:
    void initTestCase() {
        QCoreApplication::setOrganizationName("Namitaly");
        QCoreApplication::setApplicationName("NI Editor Test");
        QStandardPaths::setTestModeEnabled(true);
        QString err;
        QVERIFY(fonts.loadBundled(QString(NI_ASSETS_DIR) + "/fonts", &err));
        QImage im(600, 400, QImage::Format_RGB32);
        im.fill(Qt::darkCyan);
        photo = tmp.filePath("photo.png");
        im.save(photo);
        QImage lg(200, 200, QImage::Format_ARGB32);
        lg.fill(Qt::red);
        logo = tmp.filePath("logo.png");
        lg.save(logo);
    }
    void test_typingMultiWordName() {
        DocumentModel m(doc());
        ImageProvider prov(tmp.filePath("c1"));
        PropertiesPanel panel(&m, &fonts, &prov);
        panel.show();
        panel.setSelection(0, {"a"});
        auto* te = panel.findChild<QPlainTextEdit*>("textEdit");
        te->selectAll();
        te->setFocus();
        QTest::keyClicks(te, "Ngoc Anh");
        QCOMPARE(te->toPlainText(), QStringLiteral("Ngoc Anh"));
        QCOMPARE(std::get<TextElement>(m.doc().pages[0].elements[0].data).text, QStringLiteral("Ngoc Anh"));
        te->selectAll();
        te->textCursor().removeSelectedText();
        for (QChar ch : QString::fromUtf8("Le\u0301n")) te->insertPlainText(QString(ch));  // per keystroke, like Unikey "to hop"
        QCOMPARE(std::get<TextElement>(m.doc().pages[0].elements[0].data).text, QStringLiteral("Lén"));
        QVERIFY(te->toPlainText().normalized(QString::NormalizationForm_C) == QStringLiteral("Lén"));
    }
    void test_straightenPreviewMatchesResult() {
        ImageElement ie{photo, {}, 0, 0, Qt::white};
        ImageProvider prov(tmp.filePath("c2"));
        CropToolDialog dlg(ie, QSizeF(100, 100), &prov);
        dlg.setStraighten(15);
        const QPointF previewDir = dlg.previewRotation().map(QPointF(1, 0));
        CropState c;
        c.rotationDeg = 15;
        const QTransform t = imageToFrame(c, QSize(600, 400), QSizeF(100, 100));
        const QPointF resultDir = t.map(QPointF(1, 0)) - t.map(QPointF(0, 0));
        QVERIFY2((previewDir.y() > 0) == (resultDir.y() > 0), "preview rotates the other way");
    }
    void test_autosaveRemovedOnSave() {
        MainWindow w(&fonts);
        w.setDocument(doc());
        w.setCoupleInfo({"Lan", "Minh", "", ""});
        w.autosaveNow();
        QVERIFY(QFile::exists(w.autosavePath()));
        QVERIFY(w.saveTo(tmp.filePath("saved.nidesign")));
        QVERIFY(!QFile::exists(w.autosavePath()));
    }
    void test_unchangedItemsReused() {
        DocumentModel m(doc());
        ImageProvider prov(tmp.filePath("c3"));
        CanvasView v(&m, &prov, &fonts);
        v.setPage(0);
        QGraphicsItem* before = v.itemFor("b");
        moveElements(m, 0, {"a"}, QPointF(3, 0), -1);
        QCOMPARE(v.itemFor("b"), before);
        QVERIFY(v.itemFor("a"));
    }
    void test_textItemCachesRendering() {
        DocumentModel m(doc());
        ImageProvider prov(tmp.filePath("c4"));
        CanvasView v(&m, &prov, &fonts);
        v.resize(800, 600);
        v.show();
        QVERIFY(QTest::qWaitForWindowExposed(&v));
        v.setPage(0);
        v.zoomToFit();
        auto* t = dynamic_cast<TextItem*>(v.itemFor("a"));
        v.grab();
        const int first = t->renderCount();
        v.grab();
        v.grab();
        QCOMPARE(t->renderCount(), first);
        QVERIFY(first >= 1);
    }
    void test_pageStripRendersOnlyChangedPages() {
        DocumentModel m(doc());
        ImageProvider prov(tmp.filePath("c5"));
        PageStrip strip(&m, &prov);
        QTest::qWait(500);
        const int base = strip.renderCount();
        moveElements(m, 1, {"a"}, QPointF(2, 0), -1);
        QTest::qWait(600);
        QCOMPARE(strip.renderCount() - base, 1);
        m.editDocument([](Document& d) { d.pages.append(Page{newId(), {}, {}}); }, "add");
        QTest::qWait(100);
        QCOMPARE(strip.renderCount() - base, 2);
    }
    void test_doubleClickTextOpensInlineEditor() {
        DocumentModel m(doc());
        ImageProvider prov(tmp.filePath("c6"));
        CanvasView v(&m, &prov, &fonts);
        v.resize(1000, 800);
        v.show();
        QVERIFY(QTest::qWaitForWindowExposed(&v));
        v.setPage(0);
        v.zoomToFit();
        QTest::mouseDClick(v.viewport(), Qt::LeftButton, {}, v.mapFromScene(QPointF(80, 35)));
        auto* ed = v.findChild<QPlainTextEdit*>("inlineTextEditor");
        QVERIFY(ed && ed->isVisible());
        QCOMPARE(ed->toPlainText(), QStringLiteral("Lan"));
        ed->setPlainText(QString::fromUtf8("Ngọc Ánh"));
        QTest::keyClick(ed, Qt::Key_Return, Qt::ControlModifier);
        QVERIFY(!ed->isVisible());
        QCOMPARE(std::get<TextElement>(m.doc().pages[0].elements[0].data).text, QStringLiteral("Ngọc Ánh"));
    }
    void test_logoDrawnOnCanvas() {
        Document d = doc();
        d.logo = {true, logo, QPointF(0.75, 0.25), 40, 1.0};
        DocumentModel m(d);
        ImageProvider prov(tmp.filePath("c7"));
        CanvasView v(&m, &prov, &fonts);
        v.resize(1000, 800);
        v.show();
        QVERIFY(QTest::qWaitForWindowExposed(&v));
        v.setPage(0);
        v.zoomToFit();
        const QImage g = v.viewport()->grab().toImage();
        const QColor c = g.pixelColor(v.mapFromScene(QPointF(150, 37.5)));
        QVERIFY2(c.red() > 200 && c.green() < 60, qPrintable(c.name()));
    }
    void test_exportDialogPdfForcesSrgb() {
        Document d = doc();
        d.settings.kind = DocKind::Album;
        d.settings.bleedMm = 3;
        ExportDialog dlg(d, 0);
        auto* fmt = dlg.findChild<QComboBox*>("formatBox");
        auto* col = dlg.findChild<QComboBox*>("colorBox");
        QVERIFY(fmt && col);
        fmt->setCurrentIndex(fmt->findData(int(ExportFormat::Pdf)));
        QCOMPARE(dlg.settings().color, ColorTarget::SRgb);
        QVERIFY(!col->isEnabled());
    }
};
QTEST_MAIN(TestUiReviewFixes)
#include "test_ui_review_fixes.moc"
