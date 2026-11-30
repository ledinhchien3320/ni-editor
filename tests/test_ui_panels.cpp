#include <QtTest>
#include <QDoubleSpinBox>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QStandardPaths>
#include <QTemporaryDir>
#include "document_model.h"
#include "font_library.h"
#include "font_picker.h"
#include "page_strip.h"
#include "properties_panel.h"
#include "template.h"
#include "template_browser.h"

using namespace ni;

class TestUiPanels : public QObject {
    Q_OBJECT
    QTemporaryDir tmp;
    FontLibrary fonts;
    Document doc() {
        Document d;
        d.settings.kind = DocKind::Album;
        d.settings.pageSizeMm = QSizeF(250, 300);
        d.settings.spread = true;
        for (int i = 0; i < 3; ++i) {
            Page p;
            p.id = QString("p%1").arg(i);
            Element t;
            t.id = "t";
            t.kind = ElementKind::Text;
            t.rectMm = QRectF(10, 10, 100, 30);
            t.data = TextElement{"Lan", {}};
            p.elements << t;
            d.pages << p;
        }
        return d;
    }
private slots:
    void initTestCase() {
        QCoreApplication::setOrganizationName("Namitaly");
        QCoreApplication::setApplicationName("NI Editor Test");
        QStandardPaths::setTestModeEnabled(true);
        QSettings().clear();
        QString err;
        QVERIFY(fonts.loadBundled(QString(NI_ASSETS_DIR) + "/fonts", &err));
    }
    void test_editXField() {
        DocumentModel m(doc());
        ImageProvider prov(tmp.filePath("c"));
        PropertiesPanel panel(&m, &fonts, &prov);
        panel.setSelection(0, {"t"});
        auto* x = panel.findChild<QDoubleSpinBox*>("xSpin");
        QVERIFY(x);
        QCOMPARE(x->value(), 10.0);
        x->setValue(41);
        x->setValue(42);
        QCOMPARE(m.doc().pages[0].elements[0].rectMm.x(), 42.0);
        QCOMPARE(m.undoStack()->count(), 1);
    }
    void test_textEditNormalizes() {
        DocumentModel m(doc());
        ImageProvider prov(tmp.filePath("c2"));
        PropertiesPanel panel(&m, &fonts, &prov);
        panel.setSelection(0, {"t"});
        auto* te = panel.findChild<QPlainTextEdit*>("textEdit");
        QVERIFY(te);
        te->setPlainText(QString::fromUtf8("Nguyễn"));
        QCOMPARE(std::get<TextElement>(m.doc().pages[0].elements[0].data).text, QStringLiteral("Nguyễn"));
    }
    void test_fontPickerFilterFavorites() {
        FontPicker picker(&fonts);
        fonts.setFavorite("Allura", true);
        picker.setFilterTab(FontPicker::Favorites);
        QCOMPARE(picker.visibleFamilies(), QStringList{"Allura"});
        picker.setFilterTab(FontPicker::Script);
        QVERIFY(picker.visibleFamilies().contains("Great Vibes"));
        QVERIFY(!picker.visibleFamilies().contains("Montserrat"));
        picker.setSearch("vibes");
        QCOMPARE(picker.visibleFamilies(), QStringList{"Great Vibes"});
        fonts.setFavorite("Allura", false);
    }
    void test_templateBrowserCountsByTab() {
        TemplateLibrary lib;
        lib.loadDir(QString(NI_ASSETS_DIR) + "/templates", nullptr);
        ImageProvider prov(tmp.filePath("c3"));
        TemplateBrowser b(&lib, &prov);
        for (const QString kind : {"text", "collage", "social", "album"}) QCOMPARE(b.tabCount(kind), int(lib.query(kind).size()));
        b.setImageCountFilter(3);
        QCOMPARE(b.tabCount("collage"), int(lib.query("collage", 3).size()));
    }
    void test_templateBrowserMatchesDocumentShape() {
        TemplateLibrary lib;
        lib.loadDir(QString(NI_ASSETS_DIR) + "/templates", nullptr);
        ImageProvider prov(tmp.filePath("c5"));
        TemplateBrowser b(&lib, &prov);
        b.setDocumentShape(1.5, true);  // 30x40 portrait spread
        const auto ids = b.itemIds("album");
        QVERIFY(!ids.isEmpty());
        for (const QString& id : ids) {
            const Template* t = lib.byId(id);
            QVERIFY(t->spread);
            QVERIFY2(qAbs(t->aspect - 1.5) < 0.05, qPrintable(id));
        }
    }
    void test_templateItemsHaveThumbnailSize() {
        TemplateLibrary lib;
        lib.loadDir(QString(NI_ASSETS_DIR) + "/templates", nullptr);
        ImageProvider prov(tmp.filePath("c6"));
        TemplateBrowser b(&lib, &prov);
        b.resize(380, 700);
        b.show();
        QVERIFY(QTest::qWaitForWindowExposed(&b));
        b.showKind("album");
        auto* list = b.findChild<QListWidget*>("list-album");
        QVERIFY(list);
        QVERIFY2(list->visualItemRect(list->item(0)).height() >= 140, qPrintable(QString::number(list->visualItemRect(list->item(0)).height())));
    }
    void test_pageStripReorder() {
        DocumentModel m(doc());
        ImageProvider prov(tmp.filePath("c4"));
        PageStrip strip(&m, &prov);
        QCOMPARE(strip.pageCount(), 3);
        strip.movePage(2, 0);
        QCOMPARE(m.doc().pages[0].id, QStringLiteral("p2"));
        m.undoStack()->undo();
        QCOMPARE(m.doc().pages[0].id, QStringLiteral("p0"));
        strip.addPage();
        QCOMPARE(m.doc().pages.size(), 4);
    }
};
QTEST_MAIN(TestUiPanels)
#include "test_ui_panels.moc"
