#include <QtTest>
#include <QLineEdit>
#include <QListWidget>
#include <QSignalSpy>
#include <QToolButton>
#include "document_model.h"
#include "layers_panel.h"

using namespace ni;

static Document doc3() {
    Document d;
    d.settings.pageSizeMm = QSizeF(200, 200);
    Page p;
    p.id = newId();
    const char* texts[] = {"GLOW HOUSE", "Namitaly", "Our day"};
    for (int i = 0; i < 3; ++i) {
        Element e;
        e.id = QString("e%1").arg(i);
        e.kind = ElementKind::Text;
        e.rectMm = QRectF(10 * i, 10, 50, 20);
        e.data = TextElement{texts[i], {}};
        p.elements.append(e);
    }
    d.pages.append(p);
    return d;
}

class TestUiLayers : public QObject {
    Q_OBJECT
private slots:
    void test_listsTopLayerFirst() {
        DocumentModel m(doc3());
        LayersPanel panel;
        panel.setModel(&m);
        panel.setPage(0);
        auto* list = panel.findChild<QListWidget*>("layerList");
        QVERIFY(list);
        QCOMPARE(list->count(), 3);
        QCOMPARE(panel.idAt(0), QStringLiteral("e2"));
        QCOMPARE(panel.labelAt(0), QStringLiteral("Our day"));
        QCOMPARE(panel.idAt(2), QStringLiteral("e0"));
    }
    void test_eyeAndLockButtons() {
        DocumentModel m(doc3());
        LayersPanel panel;
        panel.setModel(&m);
        panel.setPage(0);
        panel.findChild<QToolButton*>("eye_e1")->click();
        QVERIFY(m.doc().pages[0].elements[1].hidden);
        panel.findChild<QToolButton*>("lock_e0")->click();
        QVERIFY(m.doc().pages[0].elements[0].locked);
        panel.findChild<QToolButton*>("eye_e1")->click();  // rebuilt after the change, still findable
        QVERIFY(!m.doc().pages[0].elements[1].hidden);
    }
    void test_renameThroughNameField() {
        DocumentModel m(doc3());
        LayersPanel panel;
        panel.setModel(&m);
        panel.setPage(0);
        auto* edit = panel.findChild<QLineEdit*>("name_e1");
        QVERIFY(edit);
        edit->setText(QStringLiteral("Thương hiệu"));
        emit edit->editingFinished();
        QCOMPARE(m.doc().pages[0].elements[1].name, QStringLiteral("Thương hiệu"));
        QCOMPARE(panel.labelAt(1), QStringLiteral("Thương hiệu"));
    }
    void test_dragRowReorders() {
        DocumentModel m(doc3());
        LayersPanel panel;
        panel.setModel(&m);
        panel.setPage(0);
        panel.moveRow(2, 0);  // bottom layer (e0) to the top of the list
        QCOMPARE(m.doc().pages[0].elements.last().id, QStringLiteral("e0"));
        QCOMPARE(panel.idAt(0), QStringLiteral("e0"));
    }
    void test_listModelMoveAppliesToDocument() {
        DocumentModel m(doc3());
        LayersPanel panel;
        panel.setModel(&m);
        panel.setPage(0);
        auto* list = panel.findChild<QListWidget*>("layerList");
        QVERIFY(list->model()->moveRow(QModelIndex(), 2, QModelIndex(), 0));  // what an internal drag-drop does
        QTRY_COMPARE(m.doc().pages[0].elements.last().id, QStringLiteral("e0"));
        QCOMPARE(panel.idAt(0), QStringLiteral("e0"));
        QVERIFY(list->itemWidget(list->item(0)));
    }
    void test_selectionBothWays() {
        DocumentModel m(doc3());
        LayersPanel panel;
        panel.setModel(&m);
        panel.setPage(0);
        QSignalSpy spy(&panel, &LayersPanel::selectionRequested);
        panel.setSelection({"e1"});
        QCOMPARE(spy.count(), 0);  // programmatic sync does not echo
        auto* list = panel.findChild<QListWidget*>("layerList");
        QCOMPARE(list->selectedItems().size(), 1);
        list->clearSelection();
        list->item(0)->setSelected(true);
        QVERIFY(spy.count() >= 1);
        QCOMPARE(spy.last().first().toStringList(), QStringList{"e2"});
    }
};

QTEST_MAIN(TestUiLayers)
#include "test_ui_layers.moc"
