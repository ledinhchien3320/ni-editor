#include <QtTest>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QToolButton>
#include "canvas_view.h"
#include "document_model.h"
#include "floating_text_bar.h"
#include "font_library.h"
#include "image_source.h"
#include "properties_panel.h"

using namespace ni;

class TestUiFloating : public QObject {
    Q_OBJECT
    FontLibrary fonts;
    QTemporaryDir tmp;
    static Document doc() {
        Document d;
        d.settings.kind = DocKind::PhotoDecor;
        d.settings.pageSizeMm = QSizeF(300, 200);
        Page p;
        p.id = "p";
        for (const QString id : {"a", "b"}) {
            Element t;
            t.id = id;
            t.kind = ElementKind::Text;
            t.rectMm = id == "a" ? QRectF(100, 90, 100, 30) : QRectF(110, 122, 80, 12);
            TextStyle st;
            st.sizePt = id == "a" ? 30 : 12;
            t.data = TextElement{id == "a" ? "GLOW HOUSE" : "namitaly", st};
            t.groupId = "g";
            p.elements << t;
        }
        Element img;
        img.id = "img";
        img.kind = ElementKind::Image;
        img.rectMm = QRectF(10, 10, 60, 40);
        img.data = ImageElement{};
        p.elements << img;
        d.pages << p;
        return d;
    }
    static double size(DocumentModel& m, const QString& id) {
        for (const auto& e : m.doc().pages[0].elements) if (e.id == id) return std::get<TextElement>(e.data).style.sizePt;
        return -1;
    }

private slots:
    void initTestCase() { QVERIFY(fonts.loadBundled(QString(NI_ASSETS_DIR) + "/fonts", nullptr)); }

    void test_barFollowsTextSelection() {
        DocumentModel m(doc());
        ImageProvider prov(tmp.filePath("c"));
        CanvasView v(&m, &prov, &fonts);
        v.resize(1000, 700);
        v.show();
        QVERIFY(QTest::qWaitForWindowExposed(&v));
        v.zoomToFit();
        FloatingTextBar bar(&v, &fonts);
        bar.setModel(&m);
        v.selectIds({"a", "b"});
        QVERIFY(bar.isVisible());
        const QRect sel = v.selectionViewportRect();
        QVERIFY2(bar.geometry().bottom() <= sel.top() || bar.geometry().top() >= sel.bottom(), "bar must not cover the selected text");
        v.selectIds({"img"});
        QVERIFY(!bar.isVisible());
    }
    void test_sizeButtonsKeepHierarchy() {
        DocumentModel m(doc());
        ImageProvider prov(tmp.filePath("c"));
        CanvasView v(&m, &prov, &fonts);
        v.resize(1000, 700);
        v.show();
        QVERIFY(QTest::qWaitForWindowExposed(&v));
        FloatingTextBar bar(&v, &fonts);
        bar.setModel(&m);
        v.selectIds({"a", "b"});
        auto* plus = bar.findChild<QToolButton*>("sizeUp");
        QVERIFY(plus);
        plus->click();
        QVERIFY(size(m, "a") > 30);
        QVERIFY(std::abs(size(m, "a") / size(m, "b") - 2.5) < 1e-6);
        auto* hex = bar.findChild<QLineEdit*>("barColorHex");
        QVERIFY(hex);
        hex->setText("#E3A35F");
        emit hex->editingFinished();
        for (const auto& e : m.doc().pages[0].elements)
            if (e.kind == ElementKind::Text) QCOMPARE(std::get<TextElement>(e.data).style.color, QColor("#E3A35F"));
    }
    void test_inspectorSizeKeepsHierarchyForGroups() {
        DocumentModel m(doc());
        PropertiesPanel panel(&m, &fonts, nullptr);
        panel.setSelection(0, {"a", "b"});
        panel.findChild<QDoubleSpinBox*>("sizeSpin")->setValue(60);
        QCOMPARE(size(m, "a"), 60.0);
        QCOMPARE(size(m, "b"), 24.0);
    }
};

QTEST_MAIN(TestUiFloating)
#include "test_ui_floating.moc"
