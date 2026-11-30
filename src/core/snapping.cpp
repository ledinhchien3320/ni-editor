#include "snapping.h"
#include <cmath>
#include <optional>

namespace ni {

namespace {
struct Targets { QVector<double> x, y; };

Targets targets(const QVector<QRectF>& others, QRectF page, double safe) {
    Targets t;
    t.x = {page.left(), page.center().x(), page.right()};
    t.y = {page.top(), page.center().y(), page.bottom()};
    if (safe > 0) {
        t.x << page.left() + safe << page.right() - safe;
        t.y << page.top() + safe << page.bottom() - safe;
    }
    for (const auto& o : others) {
        t.x << o.left() << o.center().x() << o.right();
        t.y << o.top() << o.center().y() << o.bottom();
    }
    return t;
}

// Best (delta, target) for any anchor within threshold.
std::optional<std::pair<double, double>> best(const QVector<double>& anchors, const QVector<double>& tgts, double threshold) {
    std::optional<std::pair<double, double>> b;
    for (double a : anchors)
        for (double t : tgts) {
            const double d = t - a;
            if (std::abs(d) <= threshold && (!b || std::abs(d) < std::abs(b->first))) b = std::make_pair(d, t);
        }
    return b;
}
}  // namespace

SnapResult snapMove(QRectF r, const QVector<QRectF>& others, QRectF page, double safe, double thr) {
    SnapResult res{r, {}};
    const Targets t = targets(others, page, safe);
    if (auto bx = best({r.left(), r.center().x(), r.right()}, t.x, thr)) {
        res.rect.translate(bx->first, 0);
        res.guides.append({Qt::Vertical, bx->second});
    }
    if (auto by = best({r.top(), r.center().y(), r.bottom()}, t.y, thr)) {
        res.rect.translate(0, by->first);
        res.guides.append({Qt::Horizontal, by->second});
    }
    return res;
}

SnapResult snapResize(QRectF r, Qt::Edges edges, const QVector<QRectF>& others, QRectF page, double safe, double thr) {
    SnapResult res{r, {}};
    const Targets t = targets(others, page, safe);
    if (edges & Qt::LeftEdge)
        if (auto b = best({r.left()}, t.x, thr)) { res.rect.setLeft(b->second); res.guides.append({Qt::Vertical, b->second}); }
    if (edges & Qt::RightEdge)
        if (auto b = best({r.right()}, t.x, thr)) { res.rect.setRight(b->second); res.guides.append({Qt::Vertical, b->second}); }
    if (edges & Qt::TopEdge)
        if (auto b = best({r.top()}, t.y, thr)) { res.rect.setTop(b->second); res.guides.append({Qt::Horizontal, b->second}); }
    if (edges & Qt::BottomEdge)
        if (auto b = best({r.bottom()}, t.y, thr)) { res.rect.setBottom(b->second); res.guides.append({Qt::Horizontal, b->second}); }
    return res;
}

}  // namespace ni
