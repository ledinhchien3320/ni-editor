#include <QtTest>
#include <QSignalSpy>
#include "document_model.h"

using namespace ni;

static Document docWith3() {
    Document d;
    d.settings.pageSizeMm = QSizeF(200, 200);
    Page p;
    p.id = newId();
    for (int i = 0; i < 3; ++i) {
        Element e;
        e.id = QString("e%1").arg(i);
        e.kind = ElementKind::Text;
        e.rectMm = QRectF(10 * i, 10, 50, 20);
        e.data = TextElement{"x", {}};
        p.elements.append(e);
    }
    d.pages.append(p);
    return d;
}

class TestDocumentModel : public QObject {
    Q_OBJECT
private slots:
    void test_undoRedoMove() {
        DocumentModel m(docWith3());
        QSignalSpy spy(&m, &DocumentModel::pageChanged);
        moveElements(m, 0, {"e0"}, QPointF(5, 7), -1);
        QCOMPARE(m.doc().pages[0].elements[0].rectMm.topLeft(), QPointF(5, 17));
        QCOMPARE(spy.count(), 1);
        m.undoStack()->undo();
        QCOMPARE(m.doc().pages[0].elements[0].rectMm.topLeft(), QPointF(0, 10));
        m.undoStack()->redo();
        QCOMPARE(m.doc().pages[0].elements[0].rectMm.topLeft(), QPointF(5, 17));
    }
    void test_dragMergesIntoOneUndo() {
        DocumentModel m(docWith3());
        for (int i = 0; i < 10; ++i) moveElements(m, 0, {"e1"}, QPointF(1, 0), 42);
        QCOMPARE(m.undoStack()->count(), 1);
        QCOMPARE(m.doc().pages[0].elements[1].rectMm.x(), 20.0);
        m.undoStack()->undo();
        QCOMPARE(m.doc().pages[0].elements[1].rectMm.x(), 10.0);
    }
    void test_reorderTop() {
        DocumentModel m(docWith3());
        reorder(m, 0, "e0", 1000);
        QCOMPARE(m.doc().pages[0].elements.last().id, QStringLiteral("e0"));
        reorder(m, 0, "e0", -1);
        QCOMPARE(m.doc().pages[0].elements[1].id, QStringLiteral("e0"));
    }
    void test_groupMovesTogether() {
        DocumentModel m(docWith3());
        group(m, 0, {"e0", "e2"});
        moveElements(m, 0, {"e0"}, QPointF(0, 5), -1);
        QCOMPARE(m.doc().pages[0].elements[2].rectMm.y(), 15.0);
        QCOMPARE(m.doc().pages[0].elements[1].rectMm.y(), 10.0);
        ungroup(m, 0, {"e2"});
        moveElements(m, 0, {"e0"}, QPointF(0, 5), -1);
        QCOMPARE(m.doc().pages[0].elements[2].rectMm.y(), 15.0);
    }
    void test_lockedNotMoved() {
        DocumentModel m(docWith3());
        setLocked(m, 0, {"e0"}, true);
        moveElements(m, 0, {"e0"}, QPointF(5, 5), -1);
        QCOMPARE(m.doc().pages[0].elements[0].rectMm.topLeft(), QPointF(0, 10));
    }
    void test_dirtyFlag() {
        DocumentModel m(docWith3());
        QVERIFY(!m.isDirty());
        setText(m, 0, "e0", "Lan");
        QVERIFY(m.isDirty());
        m.markSaved();
        QVERIFY(!m.isDirty());
    }
    void test_addRemoveDuplicate() {
        DocumentModel m(docWith3());
        const QStringList dup = duplicateElements(m, 0, {"e1"}, QPointF(5, 5));
        QCOMPARE(m.doc().pages[0].elements.size(), 4);
        QCOMPARE(m.doc().pages[0].elements.last().rectMm.topLeft(), QPointF(15, 15));
        removeElements(m, 0, dup);
        QCOMPARE(m.doc().pages[0].elements.size(), 3);
    }
    void test_editDocumentUndo() {
        DocumentModel m(docWith3());
        QSignalSpy spy(&m, &DocumentModel::documentChanged);
        m.editDocument([](Document& d) { d.couple.bride = "Lan"; d.pages.append(Page{newId(), {}, {}}); }, "x");
        QCOMPARE(m.doc().pages.size(), 2);
        QCOMPARE(spy.count(), 1);
        m.undoStack()->undo();
        QCOMPARE(m.doc().pages.size(), 1);
        QVERIFY(m.doc().couple.bride.isEmpty());
    }
};
QTEST_GUILESS_MAIN(TestDocumentModel)
#include "test_document_model.moc"
