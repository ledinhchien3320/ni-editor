#include <algorithm>
#include <QApplication>
#include <QDir>
#include <QMainWindow>
#include <QPainter>
#include <QStandardPaths>
#include <iostream>
#include "font_library.h"
#include "image_source.h"
#include "template.h"
#include "main_window.h"
#include "theme.h"
#include "paths.h"
#include "auto_layout.h"
#include "canvas_view.h"
#include <QLineEdit>
#include "auto_album_dialog.h"
#include "command_palette.h"
#include "template_browser.h"
#include <QTimer>
#include "document_model.h"
#include <QToolButton>
#include <QUndoStack>

namespace {
int renderTemplateSheets(const QString& outDir, const QString& filter) {
    ni::FontLibrary fonts;
    QString err;
    if (!fonts.loadBundled(ni::assetsDir() + "/fonts", &err)) {
        std::cerr << err.toStdString() << std::endl;
        return 1;
    }
    ni::TemplateLibrary lib;
    lib.loadDir(ni::assetsDir() + "/templates", nullptr);
    ni::ImageProvider prov(QDir::temp().filePath("ni-sheet-cache"));
    const QString ph = QDir::temp().filePath("ni-placeholders");
    QDir().mkpath(outDir);
    const int cols = 6, rows = 5, cell = 320, label = 22;
    for (const QString kind : {"text", "collage", "social", "album"}) {
        auto list = lib.query(kind);
        if (!filter.isEmpty())
            list.erase(std::remove_if(list.begin(), list.end(), [&](const ni::Template* t) { return !t->id.contains(filter); }), list.end());
        for (int start = 0, sheetNo = 1; start < list.size(); start += cols * rows, ++sheetNo) {
            QImage sheet(cols * cell, rows * (cell + label), QImage::Format_RGB32);
            sheet.fill(QColor(225, 225, 225));
            QPainter p(&sheet);
            for (int i = start; i < std::min<int>(list.size(), start + cols * rows); ++i) {
                const int k = i - start;
                const QRect r((k % cols) * cell, (k / cols) * (cell + label), cell, cell);
                QImage th = ni::renderTemplateThumb(*list[i], QSize(cell - 16, cell - 16), prov, ph);
                p.drawImage(r.center() - QPoint(th.width() / 2, th.height() / 2), th);
                p.setPen(Qt::black);
                p.drawText(QRect(r.left(), r.bottom(), cell, label), Qt::AlignCenter, list[i]->id);
            }
            p.end();
            sheet.save(QDir(outDir).filePath(QStringLiteral("%1-%2.png").arg(kind).arg(sheetNo)));
        }
    }
    return 0;
}
}  // namespace

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    QApplication::setOrganizationName("Namitaly");
    QApplication::setApplicationName("NI Editor");
    QApplication::setApplicationVersion(QStringLiteral(NI_VERSION));
    const QStringList args = app.arguments();
    const int sheetIdx = args.indexOf("--render-template-sheet");
    if (sheetIdx >= 0 && sheetIdx + 1 < args.size())
        return renderTemplateSheets(args[sheetIdx + 1], sheetIdx + 2 < args.size() ? args[sheetIdx + 2] : QString());

    ni::applyTheme(app);
    ni::FontLibrary fonts;
    QString err;
    fonts.loadBundled(ni::assetsDir() + "/fonts", &err);
    fonts.loadUserFonts();
    ni::MainWindow w(&fonts);

    const int aaIdx = args.indexOf("--screenshot-auto-album");
    if (aaIdx >= 0 && aaIdx + 1 < args.size()) {
        // The "Dàn album" dialog for a 25×35 album, photos spread over a wedding day (args after the dir are photos).
        const QString dir = args[aaIdx + 1];
        QDir().mkpath(dir);
        ni::DocSettings s;
        s.kind = ni::DocKind::Album;
        s.pageSizeMm = QSizeF(250, 350);
        s.spread = true;
        auto* dlg = new ni::AutoAlbumDialog(&w.templateLibrary(), s, w.imageProvider());
        QVector<ni::AlbumPhoto> photos;
        const QStringList files = args.mid(aaIdx + 2);
        const QTime starts[] = {QTime(7, 30), QTime(10, 0), QTime(11, 30), QTime(18, 0)};
        for (int i = 0; i < files.size(); ++i) {
            ni::AlbumPhoto p = ni::loadAlbumPhoto(files[i]);
            p.taken = QDateTime(QDate(2026, 12, 7), starts[i * 4 / std::max<qsizetype>(1, files.size())]).addSecs((i % 16) * 70);
            p.rating = (i % 13 == 6) ? 5 : 0;
            photos << p;
        }
        dlg->resize(1180, 760);
        dlg->show();
        dlg->setPhotos(photos);
        QTimer::singleShot(3500, dlg, [dlg, dir] {
            dlg->grab().save(dir + "/auto-album.png");
            QApplication::quit();
        });
        return app.exec();
    }

    const int edIdx = args.indexOf("--screenshot-album-editor");
    if (edIdx >= 0 && edIdx + 1 < args.size()) {
        // The album editor: two thirds of the photos laid out, all of them in "Kho ảnh", suggestions under the page.
        const QString dir = args[edIdx + 1];
        QDir().mkpath(dir);
        ni::Document d;
        d.settings.kind = ni::DocKind::Album;
        d.settings.pageSizeMm = QSizeF(250, 350);
        d.settings.spread = true;
        d.pages << ni::Page{ni::newId(), {}, {}};
        w.setDocument(d);
        w.resize(1680, 1020);
        w.show();
        const QStringList photos = args.mid(edIdx + 2);
        w.autoLayoutAlbum(photos.mid(0, photos.size() * 2 / 3));
        ni::addToPhotoPool(*w.model(), photos);
        for (auto* b : w.findChildren<QToolButton*>("railButton"))
            if (b->text() == QStringLiteral("Kho ảnh")) b->click();
        QTimer::singleShot(4000, &w, [&w, dir] {
            w.canvas()->zoomToFit();
            QTimer::singleShot(2500, &w, [&w, dir] {
                w.grab().save(dir + "/album-editor.png");
                w.model()->undoStack()->setClean();  // no "save changes?" on the way out
                QApplication::quit();
            });
        });
        return app.exec();
    }

    const int uiIdx = args.indexOf("--screenshot-ui");
    if (uiIdx >= 0 && uiIdx + 1 < args.size()) {
        // Screenshots of the welcome screen and of the editor with the photo tray (args after the dir are photos).
        const QString dir = args[uiIdx + 1];
        QDir().mkpath(dir);
        w.resize(1680, 1020);
        w.show();
        const QStringList photos = args.mid(uiIdx + 2);
        QTimer::singleShot(800, &w, [&w, dir, photos] {
            w.grab().save(dir + "/welcome.png");
            if (photos.isEmpty()) { QApplication::quit(); return; }
            w.openPhotos(photos);
            const auto texts = w.templateLibrary().query("text");
            if (!texts.isEmpty()) w.insertTextDecor(texts[texts.size() / 3]->id);
            QTimer::singleShot(2500, &w, [&w, dir] {
                w.canvas()->zoomToFit();
                if (auto* tb = w.findChild<ni::TemplateBrowser*>()) tb->setStyleFilter(QStringLiteral("Nghi lễ"));
                QTimer::singleShot(1500, &w, [&w, dir] {
                    w.grab().save(dir + "/editor.png");
                    w.canvas()->setGridFlags(ni::CanvasView::GridThirds | ni::CanvasView::GridCenter);
                    w.showLayers();
                    QTimer::singleShot(400, &w, [&w, dir] {
                        w.grab().save(dir + "/layers.png");
                        w.canvas()->setGridFlags(0);
                        auto* pal = w.buildCommandPalette();
                        pal->show();
                        pal->findChild<QLineEdit*>("paletteSearch")->setText(QStringLiteral("glow"));
                        QTimer::singleShot(400, &w, [pal, dir] {
                            pal->grab().save(dir + "/palette.png");
                            QApplication::quit();
                        });
                    });
                });
            });
        });
        return app.exec();
    }
    const int shotIdx = args.indexOf("--screenshot");
    if (shotIdx >= 0 && shotIdx + 1 < args.size()) {
        // Demo: a 30x40 album spread filled by the auto layout with the given photos (args after the png path).
        ni::Document d;
        d.settings.kind = ni::DocKind::Album;
        d.settings.pageSizeMm = QSizeF(300, 400);
        d.settings.spread = true;
        d.settings.bleedMm = 3;
        d.couple = {QStringLiteral("Ngọc Ánh"), QStringLiteral("Đức Huy"), QStringLiteral("12.12.2026"), QStringLiteral("Glow House")};
        d.pages << ni::Page{ni::newId(), {}, {}};
        w.setDocument(d);
        w.resize(1600, 1000);
        w.show();
        const QStringList photos = args.mid(shotIdx + 2);
        if (!photos.isEmpty()) w.autoLayoutAlbum(photos);
        QTimer::singleShot(6000, &w, [&w, out = args[shotIdx + 1]] {
            w.canvas()->zoomToFit();
            QTimer::singleShot(300, &w, [&w, out] { w.grab().save(out); QApplication::quit(); });
        });
        return app.exec();
    }

    w.show();
    const bool recovered = w.checkAutosaveRecovery();
    const QStringList files = args.mid(1).filter(".nidesign");
    if (!recovered && !files.isEmpty()) w.openFile(files.first());
    // otherwise the welcome screen shows: drop photos there or pick a kind of design
    return app.exec();
}
