#pragma once
#include <QRectF>
#include <QVector>

namespace ni {

struct SnapGuide {
    Qt::Orientation orientation;  // Vertical = a vertical line at x = posMm
    double posMm;
};
struct SnapResult {
    QRectF rect;
    QVector<SnapGuide> guides;
};

// Snaps the left/center/right and top/middle/bottom of `moving` to page edges, page center, safe margins
// and the edges/centers of `others` (pass the spread fold as a zero-width rect). Axes are independent.
SnapResult snapMove(QRectF moving, const QVector<QRectF>& others, QRectF pageMm, double safeMarginMm, double thresholdMm);
// Snaps only the edges being dragged.
SnapResult snapResize(QRectF rect, Qt::Edges activeEdges, const QVector<QRectF>& others, QRectF pageMm, double safeMarginMm, double thresholdMm);

}  // namespace ni
