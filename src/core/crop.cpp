#include "crop.h"
#include <QtMath>
#include <algorithm>

namespace ni {

namespace {
double coverBase(QSize img, QSizeF frame) {
    if (img.isEmpty()) return 1.0;
    return std::max(frame.width() / img.width(), frame.height() / img.height());
}
// Extents of the rotated frame measured in image pixels at absolute scale k.
QSizeF rotatedExtentPx(QSizeF frame, double rotDeg, double k) {
    const double r = qDegreesToRadians(rotDeg);
    const double c = std::abs(std::cos(r)), s = std::abs(std::sin(r));
    return QSizeF((frame.width() * c + frame.height() * s) / k, (frame.width() * s + frame.height() * c) / k);
}
}  // namespace

QTransform imageToFrame(const CropState& c, QSize img, QSizeF frame) {
    const double W = img.width(), H = img.height();
    const double k = coverBase(img, frame) * c.scale;
    QTransform flip(c.flipH ? -1 : 1, 0, 0, c.flipV ? -1 : 1, c.flipH ? W : 0, c.flipV ? H : 0);
    QTransform rot;
    rot.rotate(c.rotationDeg);
    return flip * QTransform::fromTranslate(-c.center.x() * W, -c.center.y() * H) * QTransform::fromScale(k, k) * rot *
           QTransform::fromTranslate(frame.width() / 2, frame.height() / 2);
}

CropState clampCrop(CropState c, QSize img, QSizeF frame) {
    if (img.isEmpty() || frame.isEmpty()) return c;
    const double W = img.width(), H = img.height();
    const double s0 = coverBase(img, frame);
    const QSizeF need = rotatedExtentPx(frame, c.rotationDeg, 1.0);  // in frame units
    const double minK = std::max(need.width() / W, need.height() / H);
    c.scale = std::max(c.scale, minK / s0);
    const QSizeF ext = rotatedExtentPx(frame, c.rotationDeg, s0 * c.scale);
    const double cx = std::clamp(c.center.x() * W, ext.width() / 2, W - ext.width() / 2);
    const double cy = std::clamp(c.center.y() * H, ext.height() / 2, H - ext.height() / 2);
    c.center = QPointF(cx / W, cy / H);
    return c;
}

CropState autoFill(QSize img, QSizeF frame, QPointF focus) {
    CropState c;
    c.center = focus;
    return clampCrop(c, img, frame);
}

QPolygonF visibleSourcePolygon(const CropState& c, QSize img, QSizeF frame) {
    bool ok = false;
    QTransform inv = imageToFrame(c, img, frame).inverted(&ok);
    if (!ok) return {};
    return inv.map(QPolygonF(QRectF(QPointF(0, 0), frame)));
}

double effectiveDpi(const CropState& c, QSize img, QSizeF frameMm) {
    const double k = coverBase(img, frameMm) * c.scale;  // mm per image pixel
    return k > 0 ? 25.4 / k : 0;
}

ResolutionLevel resolutionLevel(double dpi) {
    if (dpi >= 300) return ResolutionLevel::Ok;
    if (dpi >= 200) return ResolutionLevel::Warn;
    return ResolutionLevel::Bad;
}

CropState cropFromSourceRect(QRectF src, QSize img, QSizeF frame, double rotationDeg, bool flipH, bool flipV) {
    CropState c;
    c.rotationDeg = rotationDeg;
    c.flipH = flipH;
    c.flipV = flipV;
    c.userAdjusted = true;
    const double W = img.width(), H = img.height();
    QPointF ctr = src.center();
    if (flipH) ctr.setX(W - ctr.x());
    if (flipV) ctr.setY(H - ctr.y());
    c.center = QPointF(ctr.x() / W, ctr.y() / H);
    const double k = std::min(frame.width() / src.width(), frame.height() / src.height());
    c.scale = k / coverBase(img, frame);
    return clampCrop(c, img, frame);
}

}  // namespace ni
