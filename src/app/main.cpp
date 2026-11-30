#include <QApplication>
#include <QDir>
#include <QMainWindow>
#include <QPainter>
#include <QStandardPaths>
#include <iostream>
#include "font_library.h"
#include "image_source.h"
#include "template.h"

namespace {
int renderTemplateSheets(const QString& outDir) {
    ni::FontLibrary fonts;
    QString err;
    if (!fonts.loadBundled(QStringLiteral(NI_ASSETS_DIR) + "/fonts", &err)) {
        std::cerr << err.toStdString() << std::endl;
        return 1;
    }
    ni::TemplateLibrary lib;
    lib.loadDir(QStringLiteral(NI_ASSETS_DIR) + "/templates", nullptr);
    ni::ImageProvider prov(QDir::temp().filePath("ni-sheet-cache"));
    const QString ph = QDir::temp().filePath("ni-placeholders");
    QDir().mkpath(outDir);
    const int cols = 6, rows = 5, cell = 320, label = 22;
    for (const QString kind : {"text", "collage", "social", "album"}) {
        const auto list = lib.query(kind);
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
    const QStringList args = app.arguments();
    const int sheetIdx = args.indexOf("--render-template-sheet");
    if (sheetIdx >= 0 && sheetIdx + 1 < args.size()) return renderTemplateSheets(args[sheetIdx + 1]);
    QMainWindow w;
    w.setWindowTitle("NI Editor");
    w.resize(1400, 900);
    w.show();
    return app.exec();
}
