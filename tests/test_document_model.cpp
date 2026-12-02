#include <QtTest>
#include <QSignalSpy>
#include "document_json.h"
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
    void test_scaledElementScalesGeometryAndType() {
        Element e;
        e.id = "t";
        e.kind = ElementKind::Text;
        e.rectMm = QRectF(20, 30, 40, 10);
        TextStyle st;
        st.sizePt = 20;
        st.outlineWidthMm = 0.4;
        st.shadowBlurMm = 1.0;
        st.shadowOffsetMm = QPointF(0.5, 1.0);
        e.data = TextElement{"GLOW HOUSE", st};
        const Element s = scaledElement(e, QPointF(10, 10), 1.5);
        QCOMPARE(s.rectMm, QRectF(25, 40, 60, 15));  // anchor-relative: (20-10)*1.5+10, (30-10)*1.5+10
        const auto& t = std::get<TextElement>(s.data).style;
        QCOMPARE(t.sizePt, 30.0);
        QCOMPARE(t.outlineWidthMm, 0.6);
        QCOMPARE(t.shadowBlurMm, 1.5);
        QCOMPARE(t.shadowOffsetMm, QPointF(0.75, 1.5));
    }
    void test_scaleElementsIsOneUndoPerGesture() {
        DocumentModel m(docWith3());
        const QVector<Element> orig{m.doc().pages[0].elements[0], m.doc().pages[0].elements[1]};
        for (double k : {1.1, 1.3, 2.0}) scaleElements(m, 0, orig, QPointF(0, 10), k, 77);
        QCOMPARE(m.doc().pages[0].elements[1].rectMm, QRectF(20, 10, 100, 40));
        QCOMPARE(std::get<TextElement>(m.doc().pages[0].elements[1].data).style.sizePt, 48.0);
        QCOMPARE(m.doc().pages[0].elements[2].rectMm, QRectF(20, 10, 50, 20));  // not part of the selection
        m.undoStack()->undo();
        QCOMPARE(m.doc().pages[0].elements[1].rectMm, QRectF(10, 10, 50, 20));
    }
    void test_selectionUnitIsTheGroup() {
        DocumentModel m(docWith3());
        const QString g = group(m, 0, {"e0", "e1"});
        QVERIFY(!g.isEmpty());
        const Page& p = m.doc().pages[0];
        QCOMPARE(selectionUnit(p, "e1"), QStringList({"e0", "e1"}));
        QCOMPARE(selectionUnit(p, "e2"), QStringList({"e2"}));
    }
    void test_alignToSelectionBounds() {
        DocumentModel m(docWith3());  // e0 (0,10) e1 (10,10) e2 (20,10), each 50×20
        moveElements(m, 0, {"e1"}, QPointF(0, 30), -1);
        alignElements(m, 0, {"e0", "e1", "e2"}, AlignHow::Bottom);
        for (const auto& e : m.doc().pages[0].elements) QCOMPARE(e.rectMm.bottom(), 60.0);
        alignElements(m, 0, {"e0", "e1", "e2"}, AlignHow::HCenter);
        for (const auto& e : m.doc().pages[0].elements) QCOMPARE(e.rectMm.center().x(), 35.0);  // centre of bounds 0..70
    }
    void test_distributeEvenGaps() {
        DocumentModel m(docWith3());
        moveElements(m, 0, {"e1"}, QPointF(5, 0), -1);   // e1 at x=15
        moveElements(m, 0, {"e2"}, QPointF(80, 0), -1);  // e2 at x=100
        distributeElements(m, 0, {"e0", "e1", "e2"}, Qt::Horizontal);
        const auto& els = m.doc().pages[0].elements;
        QCOMPARE(els[1].rectMm.left() - els[0].rectMm.right(), els[2].rectMm.left() - els[1].rectMm.right());
        QCOMPARE(els[0].rectMm.left(), 0.0);   // outermost stay put
        QCOMPARE(els[2].rectMm.left(), 100.0);
    }
    void test_renameAndLabel() {
        DocumentModel m(docWith3());
        QCOMPARE(layerLabel(m.doc().pages[0].elements[0]), QStringLiteral("x"));
        renameElement(m, 0, "e1", QStringLiteral("Tiêu đề"));
        QCOMPARE(m.doc().pages[0].elements[1].name, QStringLiteral("Tiêu đề"));
        QCOMPARE(layerLabel(m.doc().pages[0].elements[1]), QStringLiteral("Tiêu đề"));
        const auto back = fromJson(toJson(m.doc()), nullptr);
        QCOMPARE(back->pages[0].elements[1].name, QStringLiteral("Tiêu đề"));
        m.undoStack()->undo();
        QVERIFY(m.doc().pages[0].elements[1].name.isEmpty());
    }
    void test_moveToIndex() {
        DocumentModel m(docWith3());
        moveToIndex(m, 0, "e0", 2);
        QCOMPARE(m.doc().pages[0].elements[2].id, QStringLiteral("e0"));
        moveToIndex(m, 0, "e0", -5);  // clamped
        QCOMPARE(m.doc().pages[0].elements[0].id, QStringLiteral("e0"));
    }
    void test_photoPoolAndUsage() {
        DocumentModel m(docWith3());
        addToPhotoPool(m, {"/a.jpg", "/b.jpg", "/a.jpg"});
        QCOMPARE(m.doc().photoPool, (QStringList{"/a.jpg", "/b.jpg"}));
        addToPhotoPool(m, {"/b.jpg", "/c.jpg"});
        QCOMPARE(m.doc().photoPool.size(), 3);
        const auto back = fromJson(toJson(m.doc()), nullptr);
        QCOMPARE(back->photoPool, m.doc().photoPool);
        m.undoStack()->undo();
        QCOMPARE(m.doc().photoPool.size(), 2);
        removeFromPhotoPool(m, {"/a.jpg"});
        QCOMPARE(m.doc().photoPool, QStringList{"/b.jpg"});

        Document d = docWith3();
        for (int i = 0; i < 2; ++i) {
            Element e;
            e.id = newId();
            e.kind = ElementKind::Image;
            ImageElement im;
            im.path = "/a.jpg";
            e.data = im;
            d.pages[0].elements << e;
        }
        const auto use = photoUsage(d);
        QCOMPARE(use.value("/a.jpg"), 2);
        QCOMPARE(use.value("/b.jpg"), 0);
    }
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
