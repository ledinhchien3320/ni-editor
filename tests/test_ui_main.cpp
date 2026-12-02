#include <QtTest>
#include "layout_suggestion_bar.h"
#include "album_planner.h"
#include "command_palette.h"
#include <QTableWidget>
#include "layers_panel.h"
#include <QListWidget>
#include "photo_tray.h"
#include "properties_panel.h"
#include <QSignalSpy>
#include <QMenu>
#include <QToolButton>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QLineEdit>
#include "canvas_items.h"
#include "canvas_view.h"
#include "dialogs.h"
#include "document_json.h"
#include "font_library.h"
#include "main_window.h"
#include "photo_pool_panel.h"

using namespace ni;

class TestUiMain : public QObject {
    Q_OBJECT
    QTemporaryDir tmp;
    FontLibrary fonts;
    QStringList photos;
private slots:
    void initTestCase() {
        QCoreApplication::setOrganizationName("Namitaly");
        QCoreApplication::setApplicationName("NI Editor Test");
        QStandardPaths::setTestModeEnabled(true);
        QString err;
        QVERIFY(fonts.loadBundled(QString(NI_ASSETS_DIR) + "/fonts", &err));
        for (int i = 0; i < 12; ++i) {
            QImage img(i % 3 == 0 ? 400 : 600, i % 3 == 0 ? 600 : 400, QImage::Format_RGB32);
            img.fill(QColor::fromHsv(i * 30, 120, 200));
            photos << tmp.filePath(QString("p%1.jpg").arg(i, 2, 10, QChar('0')));
            img.save(photos.last());
        }
    }
    void test_newAlbumDialogCreatesSpreads() {
        NewDocumentDialog dlg;
        dlg.selectAlbum(QStringLiteral("30x40"), true, true, 10);
        Document d = dlg.document();
        QCOMPARE(d.settings.kind, DocKind::Album);
        QCOMPARE(d.pages.size(), 10);
        QVERIFY(d.settings.spread);
        QCOMPARE(d.settings.pageSizeMm, QSizeF(300, 400));
        QCOMPARE(d.settings.bleedMm, 3.0);
        dlg.selectAlbum(QStringLiteral("25x35"), true, true, 10);
        QCOMPARE(dlg.document().settings.pageSizeMm, QSizeF(250, 350));
        dlg.selectAlbum(QStringLiteral("25x35"), false, true, 10);
        QCOMPARE(dlg.document().settings.pageSizeMm, QSizeF(350, 250));
        dlg.selectSocial(QStringLiteral("social-2x3"));
        QCOMPARE(qRound(dlg.document().settings.pageSizeMm.height() / dlg.document().settings.pageSizeMm.width() * 100), 150);
        dlg.selectSocial(QStringLiteral("social-9x16"));
        QCOMPARE(dlg.document().settings.kind, DocKind::Social);
        QCOMPARE(dlg.document().settings.bleedMm, 0.0);
    }
    void test_coupleInfoUpdatesTexts() {
        MainWindow w(&fonts);
        Document d;
        d.settings.pageSizeMm = QSizeF(200, 200);
        Page p;
        p.id = newId();
        Element t;
        t.id = "t";
        t.kind = ElementKind::Text;
        t.rectMm = QRectF(10, 10, 100, 30);
        t.data = TextElement{"{{bride}} & {{groom}}", {}};
        p.elements << t;
        d.pages << p;
        w.setDocument(d);
        w.setCoupleInfo({QStringLiteral("Ngọc Ánh"), QStringLiteral("Đức Huy"), "", ""});
        auto* item = dynamic_cast<TextItem*>(w.canvas()->itemFor("t"));
        QVERIFY(item);
        QCOMPARE(item->displayText(), QStringLiteral("Ngọc Ánh & Đức Huy"));
    }
    void test_hoverPreviewNeverTouchesTheDesign() {
        MainWindow w(&fonts);
        Document d;
        d.settings.kind = DocKind::PhotoDecor;
        d.settings.pageSizeMm = QSizeF(200, 150);
        d.pages << Page{newId(), {}, {}};
        w.setDocument(d);
        const QString textId = w.templateLibrary().query("text").first()->id;
        w.previewTemplate(textId);
        QVERIFY(w.canvas()->hasPreview());
        QCOMPARE(w.document().pages[0].elements.size(), 0);
        QCOMPARE(w.model()->undoStack()->count(), 0);
        w.clearTemplatePreview();
        QVERIFY(!w.canvas()->hasPreview());
    }
    void test_insertDecorationAddsOrnament() {
        MainWindow w(&fonts);
        Document d;
        d.settings.kind = DocKind::PhotoDecor;
        d.settings.pageSizeMm = QSizeF(200, 150);
        d.pages << Page{newId(), {}, {}};
        w.setDocument(d);
        w.insertDecoration("reportage-01");
        QCOMPARE(w.document().pages[0].elements.size(), 1);
        const Element& e = w.document().pages[0].elements[0];
        QCOMPARE(e.kind, ElementKind::Decoration);
        QVERIFY(std::abs(e.rectMm.width() / e.rectMm.height() - 1.5) < 0.01);  // keeps the ornament's own shape
        QCOMPARE(w.canvas()->selectedIds(), QStringList({e.id}));
    }
    void test_coupleDialogEditsBrand() {
        CoupleInfo c;
        CoupleInfoDialog dlg(c);
        auto* studio = dlg.findChild<QLineEdit*>("studioEdit");
        auto* set = dlg.findChild<QLineEdit*>("setEdit");
        QVERIFY(studio && set);
        QCOMPARE(studio->text(), QStringLiteral("NAMITALY STUDIO"));
        QCOMPARE(set->text(), QStringLiteral("GLOW HOUSE"));
        studio->setText(QStringLiteral("  Namitaly  "));
        set->clear();
        QCOMPARE(dlg.info().studio, QStringLiteral("Namitaly"));
        QVERIFY(dlg.info().brandSet.isEmpty());
    }
    void test_exportDialogDefaultsSocial() {
        Document d;
        d.settings.kind = DocKind::Social;
        d.settings.pageSizeMm = QSizeF(91.44, 114.3);
        d.pages << Page{newId(), {}, {}};
        ExportDialog dlg(d, 0);
        const ExportSettings s = dlg.settings();
        QCOMPARE(s.format, ExportFormat::Jpeg);
        QCOMPARE(s.color, ColorTarget::SRgb);
        QVERIFY(!s.includeBleed);
    }
    void test_openWithMissingImagesShowsRelink() {
        Document d;
        d.settings.pageSizeMm = QSizeF(200, 200);
        Page p;
        p.id = newId();
        Element f;
        f.id = "f";
        f.kind = ElementKind::Image;
        f.rectMm = QRectF(0, 0, 100, 100);
        f.data = ImageElement{tmp.filePath("gone/missing.jpg"), {}, 0, 0, Qt::white};
        p.elements << f;
        d.pages << p;
        QString err;
        QVERIFY(saveDocument(d, tmp.filePath("missing.nidesign"), &err));
        MainWindow w(&fonts);
        QVERIFY(w.openFile(tmp.filePath("missing.nidesign")));
        auto* dlg = w.findChild<QDialog*>("relinkDialog");
        QVERIFY(dlg);
        QVERIFY(dlg->isVisible());
    }
    void test_autoLayoutMenuFillsAlbum() {
        MainWindow w(&fonts);
        NewDocumentDialog nd;
        nd.selectAlbum(QStringLiteral("30x40"), true, true, 1);
        w.setDocument(nd.document());
        w.autoLayoutAlbum(photos);
        QStringList placed;
        for (const auto& pg : w.document().pages)
            for (const auto& e : pg.elements)
                if (auto* im = std::get_if<ImageElement>(&e.data))
                    if (!im->path.isEmpty()) placed << im->path;
        QCOMPARE(placed.size(), photos.size());
        QCOMPARE(QSet<QString>(placed.begin(), placed.end()).size(), photos.size());
        QVERIFY(w.document().pages.size() >= 3);
    }
    void test_gridMenuTogglesCanvasGrid() {
        MainWindow w(&fonts);
        w.openPhotos({photos[0]});
        auto* b = w.findChild<QToolButton*>("gridButton");
        QVERIFY(b && b->menu());
        QAction* thirds = nullptr;
        for (QAction* a : b->menu()->actions()) if (a->objectName() == "gridThirds") thirds = a;
        QVERIFY(thirds && thirds->isCheckable());
        const bool was = w.findChild<CanvasView*>()->gridFlags() & CanvasView::GridThirds;
        thirds->trigger();
        QCOMPARE(bool(w.findChild<CanvasView*>()->gridFlags() & CanvasView::GridThirds), !was);
        thirds->trigger();
    }
    void test_focusModeHidesPanels() {
        MainWindow w(&fonts);
        w.openPhotos({photos[0]});
        w.show();
        auto* props = w.findChild<PropertiesPanel*>();
        QVERIFY(props && props->isVisible());
        w.setFocusMode(true);
        QVERIFY(w.isFocusMode());
        QVERIFY(!props->isVisible());
        QVERIFY(!w.findChild<QWidget*>("topbar")->isVisible());
        QVERIFY(w.findChild<CanvasView*>()->isVisible());
        w.setFocusMode(false);
        QVERIFY(props->isVisible());
    }
    void test_quickExportMenuWritesNextToPhoto() {
        MainWindow w(&fonts);
        w.openPhotos({photos[1]});
        auto* b = w.findChild<QToolButton*>("quickExportButton");
        QVERIFY(b && b->menu());
        QStringList names;
        for (QAction* a : b->menu()->actions()) names << a->objectName();
        for (const char* n : {"quickPrint", "quickFacebook", "quickInstagram", "quickStory", "quickOriginal"}) QVERIFY2(names.contains(n), n);
        QSignalSpy spy(w.exportQueue(), &ExportQueue::finished);
        for (QAction* a : b->menu()->actions()) if (a->objectName() == "quickOriginal") a->trigger();
        QVERIFY(spy.wait(20000));
        QVERIFY(spy.first().at(1).toBool());
        const QString dir = trayPaths(photos[1]).folder;
        QVERIFY2(!QDir(dir).entryList({"*_original.jpg"}).isEmpty(), qPrintable(QDir(dir).entryList().join(",")));
    }
    void test_layersRailShowsPanelAndSyncsSelection() {
        MainWindow w(&fonts);
        w.openPhotos({photos[2]});
        w.insertDecoration(QStringLiteral("reportage-01"));
        auto* panel = w.findChild<LayersPanel*>();
        QVERIFY(panel);
        w.showLayers();
        QVERIFY(panel->isVisibleTo(&w));
        const QString top = panel->idAt(0);
        QVERIFY(!top.isEmpty());
        emit panel->selectionRequested({top});
        QCOMPARE(w.canvas()->selectedIds(), QStringList{top});
        w.canvas()->selectIds({});
        QVERIFY(panel->findChild<QListWidget*>("layerList")->selectedItems().isEmpty());
    }
    void test_commandPaletteListsMenusAndTemplates() {
        MainWindow w(&fonts);
        w.openPhotos({photos[3]});
        std::unique_ptr<CommandPalette> pal(w.buildCommandPalette());
        QVERIFY(pal->visibleCount() > 40);  // menu actions + text templates
        pal->findChild<QLineEdit*>("paletteSearch")->setText(QStringLiteral("glow house"));
        QVERIFY(pal->visibleCount() >= 1);
        pal->findChild<QLineEdit*>("paletteSearch")->setText(QStringLiteral("xuat nhanh instagram"));
        QCOMPARE(pal->visibleCount(), 1);
    }
    void test_shortcutSheetListsKeys() {
        ShortcutsDialog dlg;
        auto* table = dlg.findChild<QTableWidget*>("shortcutTable");
        QVERIFY(table);
        QVERIFY(table->rowCount() >= 18);
        QStringList keys;
        for (int r = 0; r < table->rowCount(); ++r) keys << table->item(r, 1)->text();
        for (const char* k : {"Ctrl+K", "Ctrl+G", "F", "\\"}) QVERIFY2(keys.contains(QString::fromUtf8(k)) || keys.join("|").contains(QString::fromUtf8(k)), k);
    }
    void test_autoAlbumReplacesOrAppends() {
        MainWindow w(&fonts);
        Document d;
        d.settings.kind = DocKind::Album;
        d.settings.pageSizeMm = QSizeF(250, 350);
        d.settings.spread = true;
        Page p;
        p.id = newId();
        d.pages << p;
        w.setDocument(d);
        QVector<AlbumPhoto> ph;
        for (int i = 0; i < 12; ++i) ph << loadAlbumPhoto(photos[i]);
        const AlbumPlan plan = planAlbumSmart(ph, w.templateLibrary(), d.settings, {});
        QVERIFY(plan.spreads.size() >= 2);
        w.applyAlbumPlan(plan, false);
        QCOMPARE(w.model()->doc().pages.size(), plan.spreads.size());
        int placed = 0;
        for (const auto& pg : w.model()->doc().pages)
            for (const auto& e : pg.elements)
                if (e.kind == ElementKind::Image && !std::get<ImageElement>(e.data).path.isEmpty()) ++placed;
        QCOMPARE(placed, 12);
        w.applyAlbumPlan(plan, true);
        QCOMPARE(w.model()->doc().pages.size(), plan.spreads.size() * 2);
        w.model()->undoStack()->undo();
        QCOMPARE(w.model()->doc().pages.size(), plan.spreads.size());
    }
    void test_layoutSuggestionsUseThePagesPhotos() {
        MainWindow w(&fonts);
        Document d;
        d.settings.kind = DocKind::Album;
        d.settings.pageSizeMm = QSizeF(250, 350);
        d.settings.spread = true;
        Page p;
        p.id = newId();
        d.pages << p;
        w.setDocument(d);
        QVector<AlbumPhoto> ph;
        for (int i = 0; i < 4; ++i) ph << loadAlbumPhoto(photos[i]);
        AlbumPlan plan;
        PlannedSpread sp;
        for (const Template* t : w.templateLibrary().query("album"))
            if (t->imageCount == 4 && t->spread && t->tags.contains("25x35-p")) { sp.templateId = t->id; break; }
        for (int i = 0; i < 4; ++i) sp.images << photos[i];
        plan.spreads << sp;
        w.applyAlbumPlan(plan, false);
        w.show();
        auto* bar = w.findChild<LayoutSuggestionBar*>();
        QVERIFY(bar);
        QTRY_VERIFY(bar->count() >= 6);
        QVERIFY(bar->isVisible());
        for (int i = 0; i < bar->count(); ++i) QCOMPARE(w.templateLibrary().byId(bar->idAt(i))->imageCount, 4);
        QTRY_VERIFY_WITH_TIMEOUT(bar->renderedCount() >= 3, 10000);  // thumbnails drawn with the page's own photos
        emit bar->hovered(bar->idAt(1));
        QVERIFY(w.findChild<CanvasView*>()->hasPreview());
        emit bar->left();
        QVERIFY(!w.findChild<CanvasView*>()->hasPreview());
        const QString pick = bar->idAt(2);
        emit bar->activated(pick);
        QStringList placed;
        for (const auto& e : w.model()->doc().pages[0].elements)
            if (auto* im = std::get_if<ImageElement>(&e.data); im && !im->path.isEmpty()) placed << im->path;
        QCOMPARE(placed.size(), 4);
        QVERIFY(w.model()->undoStack()->canUndo());
    }
    void test_photoPoolForAlbums() {
        MainWindow w(&fonts);
        Document d;
        d.settings.kind = DocKind::Album;
        d.settings.pageSizeMm = QSizeF(250, 350);
        d.settings.spread = true;
        Page p;
        p.id = newId();
        d.pages << p;
        w.setDocument(d);
        w.show();
        auto* pool = w.findChild<PhotoPoolPanel*>();
        QVERIFY(pool);
        QToolButton* rail = nullptr;
        for (auto* b : w.findChildren<QToolButton*>("railButton"))
            if (b->text() == QStringLiteral("Kho ảnh")) rail = b;
        QVERIFY(rail && rail->isVisible());
        rail->click();
        QVERIFY(pool->isVisible());
        addToPhotoPool(*w.model(), {photos[0], photos[1], photos[2], photos[3], photos[4], photos[5]});
        QCOMPARE(pool->visiblePhotos().size(), 6);
        QVector<AlbumPhoto> ph;
        for (int i = 0; i < 4; ++i) ph << loadAlbumPhoto(photos[i + 3]);  // 3 already pooled + 1 new
        const AlbumPlan plan = planAlbumSmart(ph, w.templateLibrary(), d.settings, {});
        w.applyAlbumPlan(plan, false);
        QCOMPARE(w.model()->doc().photoPool.size(), 7);  // laid-out photos join the pool
        QCOMPARE(pool->usageOf(photos[0]), 0);
        QCOMPARE(pool->usageOf(photos[6]), 1);
        pool->setFilter(PhotoPoolPanel::Unused);
        QCOMPARE(pool->visiblePhotos(), (QStringList{photos[0], photos[1], photos[2]}));
        w.model()->undoStack()->undo();
        QCOMPARE(w.model()->doc().photoPool.size(), 6);  // layout + pool are one step

        Document c;
        c.settings.kind = DocKind::Collage;
        c.settings.pageSizeMm = QSizeF(200, 200);
        c.pages << p;
        w.setDocument(c);
        QVERIFY(!rail->isVisible());  // only albums have a pool
    }
    void test_saveAndTitle() {
        MainWindow w(&fonts);
        NewDocumentDialog nd;
        nd.selectSocial("social-1x1");
        w.setDocument(nd.document());
        QVERIFY(w.saveTo(tmp.filePath("post.nidesign")));
        QVERIFY(w.windowTitle().contains("post"));
        QVERIFY(QFile::exists(tmp.filePath("post.nidesign")));
    }
};
QTEST_MAIN(TestUiMain)
#include "test_ui_main.moc"
