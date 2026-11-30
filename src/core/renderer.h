#pragma once
#include <QColorSpace>
#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include "document.h"
#include "image_source.h"
#include "paths.h"

namespace ni {

struct RenderOptions {
    int dpi = 300;
    bool includeBleed = true;
    QColorSpace target = QColorSpace::SRgb;
    bool sixteenBit = false;
    bool preview = false;  // use proxies
    int proxyMaxEdge = 2560;
    bool drawLogo = true;
    QString assetsDir = ni::assetsDir();
    QStringList* failedImages = nullptr;  // export: images that exist but could not be decoded
};

QSize renderSizePx(const Document&, const RenderOptions&);
QImage renderPage(const Document&, int pageIndex, ImageProvider&, const RenderOptions&);

// Paints a page onto any device. The painter must already map 1 unit = 1 mm with (0,0) at the page's
// top-left corner (bleed lies at negative coordinates). pxPerMm is the device resolution used to pick
// image detail and blur sizes.
void paintPage(QPainter&, const Document&, int pageIndex, ImageProvider&, const RenderOptions&, double pxPerMm);

// Shared with the canvas. boxPx is in device pixels; the painter is in pixel units.
void drawText(QPainter&, const TextElement&, const QRectF& boxPx, double pxPerMm, const CoupleInfo&);
QPainterPath textPath(const TextElement&, const QRectF& boxPx, double pxPerMm, const CoupleInfo&);

QImage renderDecoration(const QString& assetsDir, const QString& svgId, QSize px, const QColor& tint);
QImage boxBlur(const QImage& src, int radiusPx);
QColor convertColor(const QColor& srgb, const QColorSpace& target);

}  // namespace ni
