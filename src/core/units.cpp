#include "units.h"

namespace ni {

double mmToPx(double mm, int dpi) { return mm / 25.4 * dpi; }
double pxToMm(double px, int dpi) { return px * 25.4 / dpi; }
double ptToMm(double pt) { return pt * 25.4 / 72.0; }

QVector<SizePreset> sizePresets() {
    auto social = [](const QString& id, const QString& label, int w, int h) {
        return SizePreset{id, label, DocKind::Social, QSizeF(pxToMm(w, 300), pxToMm(h, 300)), false, 0.0};
    };
    return {
        {"album-25x30-p", QStringLiteral("Album 25×30 dọc"), DocKind::Album, QSizeF(250, 300), true, 3.0},
        {"album-25x30-l", QStringLiteral("Album 25×30 ngang"), DocKind::Album, QSizeF(300, 250), true, 3.0},
        {"album-25x35-p", QStringLiteral("Album 25×35 dọc"), DocKind::Album, QSizeF(250, 350), true, 3.0},
        {"album-25x35-l", QStringLiteral("Album 25×35 ngang"), DocKind::Album, QSizeF(350, 250), true, 3.0},
        {"album-30x40-p", QStringLiteral("Album 30×40 dọc"), DocKind::Album, QSizeF(300, 400), true, 3.0},
        {"album-30x40-l", QStringLiteral("Album 30×40 ngang"), DocKind::Album, QSizeF(400, 300), true, 3.0},
        social("social-1x1", QStringLiteral("Vuông 1:1"), 1080, 1080),
        social("social-4x5", QStringLiteral("Dọc 4:5"), 1080, 1350),
        social("social-2x3", QStringLiteral("Truyền thông dọc 2:3"), 1080, 1620),
        social("social-9x16", QStringLiteral("Story 9:16"), 1080, 1920),
        {"collage-a4-p", QStringLiteral("Ghép ảnh A4 dọc"), DocKind::Collage, QSizeF(210, 297), false, 3.0},
        {"collage-a4-l", QStringLiteral("Ghép ảnh A4 ngang"), DocKind::Collage, QSizeF(297, 210), false, 3.0},
    };
}

}  // namespace ni
