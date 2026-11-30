#include "auto_layout.h"
#include <cmath>
#include <limits>

namespace ni {

namespace {
int mismatches(const Template& t, const QVector<ImageInfo>& chunk) {
    int m = 0;
    for (int i = 0; i < chunk.size() && i < t.frames.size(); ++i) {
        const QString& o = t.frames[i].orientation;
        if (o == "any") continue;
        if ((o == "portrait") != chunk[i].portrait()) ++m;
    }
    return m;
}
}  // namespace

QVector<PagePlan> planAlbum(const QVector<ImageInfo>& images, const TemplateLibrary& lib, const DocSettings& s, int maxPer) {
    QVector<PagePlan> out;
    if (images.isEmpty()) return out;
    const QSizeF canvas = s.spread ? QSizeF(s.pageSizeMm.width() * 2, s.pageSizeMm.height()) : s.pageSizeMm;
    const double aspect = canvas.width() / canvas.height();
    // Use only templates of the closest album size.
    double bestDiff = std::numeric_limits<double>::max();
    for (const Template* t : lib.query("album"))
        if (t->spread == s.spread) bestDiff = std::min(bestDiff, std::abs(std::log(t->aspect / aspect)));
    QVector<const Template*> pool;
    for (const Template* t : lib.query("album")) {
        const double diff = std::abs(std::log(t->aspect / aspect));
        if (t->spread == s.spread && t->imageCount > 0 && diff <= std::log(1.15) && diff <= bestDiff + 0.02) pool.append(t);
    }
    if (pool.isEmpty()) return out;

    static const int cycle[] = {3, 2, 4, 1, 2, 3};
    int ci = 0, pos = 0, rotation = 0;
    QString prev;
    while (pos < images.size()) {
        const int remaining = images.size() - pos;
        QVector<const Template*> candidates;
        int size = 0;
        if (out.isEmpty()) {
            for (const Template* t : pool)
                if (t->tags.contains("intro") && t->imageCount == 1) candidates.append(t);
            if (!candidates.isEmpty()) size = 1;
        }
        if (candidates.isEmpty()) {
            size = std::min({cycle[ci++ % 6], maxPer, remaining});
            // fall back to the nearest size that has templates
            for (int tries = 0; candidates.isEmpty() && tries < maxPer * 2; ++tries) {
                for (const Template* t : pool)
                    if (t->imageCount == size && !t->tags.contains("intro") && !t->tags.contains("kết")) candidates.append(t);
                if (candidates.isEmpty()) size = size > 1 ? size - 1 : std::min(maxPer, remaining);
            }
            if (candidates.isEmpty()) break;
        }
        const QVector<ImageInfo> chunk = images.mid(pos, size);
        const bool singleLandscape = size == 1 && !chunk.first().portrait();
        const Template* chosen = nullptr;
        int bestScore = std::numeric_limits<int>::max();
        for (int k = 0; k < candidates.size(); ++k) {
            const Template* t = candidates[(k + rotation) % candidates.size()];
            if (t->id == prev && candidates.size() > 1) continue;
            int score = mismatches(*t, chunk) * 10;
            if (singleLandscape && !t->tags.contains("panorama") && !out.isEmpty()) score += 5;
            if (score < bestScore) { bestScore = score; chosen = t; }
        }
        if (!chosen) chosen = candidates.first();
        ++rotation;
        PagePlan p;
        p.templateId = chosen->id;
        for (const auto& i : chunk) p.images << i.path;
        out.append(p);
        prev = chosen->id;
        pos += size;
    }
    return out;
}

}  // namespace ni
