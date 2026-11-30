#pragma once
#include <QPolygonF>
#include <QRectF>
#include <QSize>
#include <QTransform>
#include "document.h"

namespace ni {

// scale = 1.0 is the smallest uniform scale at which the unrotated image covers the frame.
// center is the normalized point of the (flipped) image placed at the frame center.
QTransform imageToFrame(const CropState&, QSize imagePx, QSizeF frameSize);
CropState clampCrop(CropState, QSize imagePx, QSizeF frameSize);
CropState autoFill(QSize imagePx, QSizeF frameSize, QPointF focusNorm);
QPolygonF visibleSourcePolygon(const CropState&, QSize imagePx, QSizeF frameSize);
double effectiveDpi(const CropState&, QSize imagePx, QSizeF frameMm);

enum class ResolutionLevel { Ok, Warn, Bad };
ResolutionLevel resolutionLevel(double dpi);

CropState cropFromSourceRect(QRectF sourcePx, QSize imagePx, QSizeF frameSize, double rotationDeg, bool flipH, bool flipV);

}  // namespace ni
