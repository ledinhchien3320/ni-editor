#include <QtTest>
#include <QMenu>
#include <QMimeData>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include "canvas_items.h"
#include "canvas_view.h"
#include "document_model.h"
#include "font_library.h"
#include "image_source.h"

using namespace ni;

class TestUiCanvas : public QObject {
    Q_OBJECT
    QTemporaryDir tmp;
    FontLibrary fonts;
    QString photo;

    Document makeDoc() {
        Document d;
        d.settings.kind = DocKind::Collage;
        d.settings.pageSizeMm = QSizeF(300, 200);
        Page p;
        p.id = newId();
        Element t;
        t.id = "text";
        t.kind = ElementKind::Text;
        t.rectMm = QRectF(20, 20, 100, 30);
        TextElement te;
        te.text = "Lan & Minh";
        te.style.family = "Allura";
        te.style.sizePt = 30;
        t.data = te;
        Element f1;
        f1.id = "f1";
        f1.kind = ElementKind::Image;
        f1.rectMm = QRectF(160, 20, 100, 70);
        ImageElement i1;
        i1.path = photo;
        f1.data = i1;
        Element f2 = f1;
        f2.id = "f2";
        f2.rectMm = QRectF(160, 110, 100, 70);
        std::get<ImageElement>(f2.data).path.clear();
        p.elements = {t, f1, f2};
        d.pages.append(p);
        return d;
    }
    struct Fixture {
        std::unique_ptr<DocumentModel> model;
        std::unique_ptr<ImageProvider> prov;
        std::unique_ptr<CanvasView> view;
    };
    Fixture make() {
        Fixture f;
        f.model = std::make_unique<DocumentModel>(makeDoc());
        f.prov = std::make_unique<ImageProvider>(tmp.filePath("cache"));
        f.view = std::make_unique<CanvasView>(f.model.get(), f.prov.get(), &fonts);
        f.view->resize(1200, 900);
        f.view->show();
        QTest::qWaitForWindowExposed(f.view.get());
        f.view->setPage(0);
        f.view->zoomToFit();
        return f;
    }
    static QPoint vp(CanvasView& v, QPointF mm) { return v.mapFromScene(v.mmToScene(mm)); }
    static const Element& el(DocumentModel& m, const QString& id) {
        for (const auto& e : m.doc().pages[0].elements)
            if (e.id == id) return e;
        qFatal("no element");
        return m.doc().pages[0].elements[0];
    }
    static void drag(QWidget* w, QPoint from, QPoint to, Qt::KeyboardModifiers mods = {}) {
        QTest::mousePress(w, Qt::LeftButton, mods, from);
        for (int i = 1; i <= 5; ++i) QTest::mouseMove(w, from + (to - from) * i / 5);
        QTest::mouseRelease(w, Qt::LeftButton, mods, to);
    }

    // Two-part text decor grouped together: "GLOW HOUSE" above "namitaly".
    Fixture makeGrouped() {
        Fixture f = make();
        Element a = el(*f.model, "text");
        a.id = "big";
        a.rectMm = QRectF(20, 120, 100, 30);
        std::get<TextElement>(a.data).text = "GLOW HOUSE";
        Element b = a;
        b.id = "small";
        b.rectMm = QRectF(40, 155, 60, 12);
        std::get<TextElement>(b.data).text = "namitaly";
        std::get<TextElement>(b.data).style.sizePt = 12;
        addElements(*f.model, 0, {a, b}, "add");
        // addElements assigns fresh ids; find them back by text.
        QStringList ids;
        for (const auto& e : f.model->doc().pages[0].elements)
            if (auto* t = std::get_if<TextElement>(&e.data); t && (t->text == "GLOW HOUSE" || t->text == "namitaly")) ids << e.id;
        group(*f.model, 0, ids);
        bigId = ids[0];
        smallId = ids[1];
        return f;
    }
    QString bigId, smallId;


private slots:
    void initTestCase() {
        QStandardPaths::setTestModeEnabled(true);
        QString err;
        QVERIFY(fonts.loadBundled(QString(NI_ASSETS_DIR) + "/fonts", &err));
        QImage img(600, 400, QImage::Format_RGB32);
        img.fill(Qt::darkCyan);
        photo = tmp.filePath("photo.png");
        img.save(photo);
    }
    void test_thirdsGridSnaps() {
        auto f = make();
        f.view->setGridFlags(CanvasView::GridThirds);
        // drag the text so its centre lands ~1.5 mm from the vertical third (300/3 = 100 mm)
        const QRectF r = el(*f.model, "text").rectMm;  // centre x = 70
        drag(f.view->viewport(), vp(*f.view, r.center()), vp(*f.view, r.center() + QPointF(31.5, 40)));
        QVERIFY2(std::abs(el(*f.model, "text").rectMm.center().x() - 100.0) < 0.01, qPrintable(QString::number(el(*f.model, "text").rectMm.center().x())));
    }
    void test_backslashComparesBeforeAfter() {
        auto f = make();
        QGraphicsItem* text = f.view->itemFor("text");
        QVERIFY(text && text->isVisible());
        QTest::keyPress(f.view.get(), Qt::Key_Backslash);
        QVERIFY(!text->isVisible());
        QVERIFY(f.view->itemFor("f1")->isVisible());  // photos stay
        QTest::keyRelease(f.view.get(), Qt::Key_Backslash);
        QVERIFY(text->isVisible());
    }
    void test_contextMenuOffersArrangeActions() {
        auto f = make();
        f.view->selectIds({"text", "f1"});
        std::unique_ptr<QMenu> menu(f.view->buildContextMenu());
        QStringList names;
        std::function<void(QMenu*)> walk = [&](QMenu* m) {
            for (QAction* a : m->actions()) {
                names << a->objectName();
                if (a->menu()) walk(a->menu());
            }
        };
        walk(menu.get());
        for (const char* n : {"alignLeft", "alignHCenter", "alignBottom", "bringToFront", "sendToBack", "group", "duplicate", "delete", "lock"})
            QVERIFY2(names.contains(n), n);
        for (QAction* a : menu->findChildren<QAction*>()) if (a->objectName() == "alignTop") a->trigger();
        QCOMPARE(el(*f.model, "text").rectMm.top(), el(*f.model, "f1").rectMm.top());
    }
    void test_dragInfoShowsPositionWhileMoving() {
        auto f = make();
        QVERIFY(f.view->dragInfo().isEmpty());
        const QRectF r = el(*f.model, "text").rectMm;
        const QPoint a = vp(*f.view, r.center());
        QTest::mousePress(f.view->viewport(), Qt::LeftButton, {}, a);
        QMouseEvent mv(QEvent::MouseMove, QPointF(a + QPoint(30, 0)), f.view->viewport()->mapToGlobal(QPointF(a + QPoint(30, 0))), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(f.view->viewport(), &mv);
        QVERIFY2(f.view->dragInfo().contains("X"), qPrintable(f.view->dragInfo()));
        QTest::mouseRelease(f.view->viewport(), Qt::LeftButton, {}, a + QPoint(30, 0));
        QVERIFY(f.view->dragInfo().isEmpty());
    }
    void test_clickSelectsWholeGroup() {
        auto f = makeGrouped();
        QTest::mouseClick(f.view->viewport(), Qt::LeftButton, {}, vp(*f.view, {70, 135}));
        QCOMPARE(f.view->selectedIds().size(), 2);
        QVERIFY(f.view->selectedIds().contains(smallId));
    }
    void test_doubleClickEntersGroupAndMovesOnePart() {
        auto f = makeGrouped();
        const QPoint small = vp(*f.view, {70, 161});
        QTest::mouseClick(f.view->viewport(), Qt::LeftButton, {}, small);
        QTest::mouseDClick(f.view->viewport(), Qt::LeftButton, {}, small);
        QCOMPARE(f.view->selectedIds(), QStringList({smallId}));
        const QRectF bigBefore = el(*f.model, bigId).rectMm;
        drag(f.view->viewport(), small, vp(*f.view, {70, 181}), Qt::AltModifier);
        QVERIFY(el(*f.model, smallId).rectMm.top() > 170);
        QCOMPARE(el(*f.model, bigId).rectMm, bigBefore);  // the other part stays put
    }
    void test_groupCornerScalesAllParts() {
        auto f = makeGrouped();
        QTest::mouseClick(f.view->viewport(), Qt::LeftButton, {}, vp(*f.view, {70, 135}));
        // union bounds: (20,120)-(120,167); drag bottom-right corner outwards by ~50%
        drag(f.view->viewport(), vp(*f.view, {120, 167}), vp(*f.view, {170, 190.5}), Qt::AltModifier);
        const double big = std::get<TextElement>(el(*f.model, bigId).data).style.sizePt;
        const double small = std::get<TextElement>(el(*f.model, smallId).data).style.sizePt;
        QVERIFY2(big > 40 && big < 50, qPrintable(QString::number(big)));
        QVERIFY2(std::abs(big / small - 30.0 / 12.0) < 0.01, "parts keep their proportion");
        QVERIFY(std::abs(el(*f.model, bigId).rectMm.left() - 20) < 0.5);  // top-left anchor stays
    }
    void test_dragMovesText() {
        auto f = make();
        auto* v = f.view->viewport();
        drag(v, vp(*f.view, {70, 35}), vp(*f.view, {90, 75}));
        const QRectF r = el(*f.model, "text").rectMm;
        QVERIFY2(qAbs(r.x() - 40) < 1.0 && qAbs(r.y() - 60) < 1.0, qPrintable(QString("%1,%2").arg(r.x()).arg(r.y())));
        QCOMPARE(f.model->undoStack()->count(), 1);
        QCOMPARE(f.view->selectedIds(), QStringList{"text"});
    }
    void test_arrowNudge() {
        auto f = make();
        f.view->selectIds({"text"});
        QTest::keyClick(f.view.get(), Qt::Key_Right);
        QCOMPARE(el(*f.model, "text").rectMm.x(), 20.5);
        QTest::keyClick(f.view.get(), Qt::Key_Right, Qt::ShiftModifier);
        QCOMPARE(el(*f.model, "text").rectMm.x(), 25.5);
    }
    void test_cornerScalesTextFont() {
        auto f = make();
        f.view->selectIds({"text"});
        drag(f.view->viewport(), vp(*f.view, {120, 50}), vp(*f.view, {220, 80}));
        const auto& e = el(*f.model, "text");
        QVERIFY2(qAbs(e.rectMm.width() - 200) < 3, qPrintable(QString::number(e.rectMm.width())));
        QVERIFY(qAbs(e.rectMm.height() - 60) < 3);
        QVERIFY(qAbs(std::get<TextElement>(e.data).style.sizePt - 60) < 1.5);
    }
    void test_sideHandleKeepsFont() {
        auto f = make();
        f.view->selectIds({"text"});
        drag(f.view->viewport(), vp(*f.view, {120, 35}), vp(*f.view, {140, 35}));
        const auto& e = el(*f.model, "text");
        QVERIFY(qAbs(e.rectMm.width() - 120) < 1.5);
        QCOMPARE(std::get<TextElement>(e.data).style.sizePt, 30.0);
    }
    void test_rotateHandle() {
        auto f = make();
        f.view->selectIds({"text"});
        const QPointF center(70, 35);
        const QPointF handle = f.view->rotationHandleMm("text");
        QVERIFY(handle.y() < 20);
        drag(f.view->viewport(), vp(*f.view, handle), vp(*f.view, center + QPointF(40, 0)));
        QVERIFY2(qAbs(el(*f.model, "text").rotationDeg - 90) < 2, qPrintable(QString::number(el(*f.model, "text").rotationDeg)));
    }
    void test_snapGuideAndAltDisables() {
        auto f = make();
        // move text so its center lands 1 mm left of the page center (150): snaps to 150
        drag(f.view->viewport(), vp(*f.view, {70, 35}), vp(*f.view, {149, 35}));
        QVERIFY(qAbs(el(*f.model, "text").rectMm.center().x() - 150) < 0.01);
        f.model->undoStack()->undo();
        drag(f.view->viewport(), vp(*f.view, {70, 35}), vp(*f.view, {149, 35}), Qt::AltModifier);
        QVERIFY(qAbs(el(*f.model, "text").rectMm.center().x() - 149) < 0.6);
    }
    void test_dropFileOnFrame() {
        auto f = make();
        QMimeData mime;
        mime.setUrls({QUrl::fromLocalFile(photo)});
        const QPoint at = vp(*f.view, {210, 145});
        QDragEnterEvent enter(at, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(f.view->viewport(), &enter);
        QDropEvent drop(at, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(f.view->viewport(), &drop);
        const auto& ie = std::get<ImageElement>(el(*f.model, "f2").data);
        QCOMPARE(ie.path, photo);
        QVERIFY(!ie.crop.userAdjusted);
    }
    void test_dropTextTemplateSignals() {
        auto f = make();
        QSignalSpy spy(f.view.get(), &CanvasView::templateDropped);
        QMimeData mime;
        mime.setData("application/x-ni-template", "text-001");
        const QPoint at = vp(*f.view, {100, 150});
        QDragEnterEvent enter(at, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(f.view->viewport(), &enter);
        QVERIFY(enter.isAccepted());
        QDropEvent drop(at, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(f.view->viewport(), &drop);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy[0][0].toString(), QStringLiteral("text-001"));
        QVERIFY(QLineF(spy[0][1].toPointF(), QPointF(100, 150)).length() < 1.0);
    }
    void test_swapFrames() {
        auto f = make();
        drag(f.view->viewport(), vp(*f.view, {210, 55}), vp(*f.view, {210, 145}), Qt::ControlModifier);
        QCOMPARE(std::get<ImageElement>(el(*f.model, "f2").data).path, photo);
        QVERIFY(std::get<ImageElement>(el(*f.model, "f1").data).path.isEmpty());
        QCOMPARE(el(*f.model, "f1").rectMm, QRectF(160, 20, 100, 70));  // frames stay in place
    }
    void test_resolutionBadge() {
        auto f = make();
        // 600 px across a 100 mm frame -> ~152 DPI
        auto* item = dynamic_cast<FrameItem*>(f.view->itemFor("f1"));
        QVERIFY(item);
        QCOMPARE(item->resolutionLevel(), ResolutionLevel::Bad);
    }
    void test_deleteAndUndoShortcut() {
        auto f = make();
        f.view->selectIds({"text"});
        QTest::keyClick(f.view.get(), Qt::Key_Delete);
        QCOMPARE(f.model->doc().pages[0].elements.size(), 2);
        QTest::keyClick(f.view.get(), Qt::Key_Z, Qt::ControlModifier);
        QCOMPARE(f.model->doc().pages[0].elements.size(), 3);
    }
    void test_textDisplayResolvesVars() {
        Document d = makeDoc();
        std::get<TextElement>(d.pages[0].elements[0].data).text = "{{bride}}";
        d.couple.bride = "Lan";
        DocumentModel m(d);
        ImageProvider prov(tmp.filePath("c2"));
        CanvasView v(&m, &prov, &fonts);
        v.setPage(0);
        auto* t = dynamic_cast<TextItem*>(v.itemFor("text"));
        QVERIFY(t);
        QCOMPARE(t->displayText(), QStringLiteral("Lan"));
    }
};
QTEST_MAIN(TestUiCanvas)
#include "test_ui_canvas.moc"
