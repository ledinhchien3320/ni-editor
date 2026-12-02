#include "album_planner.h"
#include <QImageReader>
#include "photo_meta.h"
#include <QHash>
#include <QMap>
#include <QSet>
#include <algorithm>
#include <cmath>
#include <limits>

namespace ni {

AlbumPhoto loadAlbumPhoto(const QString& path) {
    AlbumPhoto a;
    a.path = path;
    const PhotoMeta m = readPhotoMeta(path);
    a.taken = m.taken;
    a.rating = m.rating;
    QImageReader r(path);
    r.setAutoTransform(true);
    QSize full = r.size();
    const QImageIOHandler::Transformations tr = r.transformation();
    if (tr & QImageIOHandler::TransformationRotate90) full.transpose();
    a.sizePx = full;
    if (full.isValid()) r.setScaledSize(full.scaled(96, 96, Qt::KeepAspectRatio).expandedTo(QSize(1, 1)));
    a.mono = isMonochrome(r.read());
    return a;
}

namespace {
struct Segment {
    QVector<AlbumPhoto> photos;
    int chapter = 0;
    bool mono = false;
};

double averageFor(AlbumDensity d) {
    switch (d) {
        case AlbumDensity::Airy: return 2.4;
        case AlbumDensity::Dense: return 5.0;
        default: return 3.4;
    }
}

// Even split of n photos into k spreads, then a breathing rhythm: every other spread lends a photo to its neighbour.
QVector<int> rhythmSizes(int n, int k, int lo, int hi, const QSet<int>& available) {
    k = std::max(1, std::min(k, n));
    QVector<int> s(k, n / k);
    for (int i = 0; i < n % k; ++i) s[(i * 2 + 1) % k] += 1;
    for (int i = 0; i + 1 < k; i += 2)
        if (s[i] - 1 >= lo && s[i + 1] + 1 <= hi) {
            s[i] -= 1;
            s[i + 1] += 1;
        }
    // every size must have layouts: move photos to a neighbour until it does
    for (int pass = 0; pass < 3; ++pass)
        for (int i = 0; i < k; ++i) {
            if (available.contains(s[i])) continue;
            const int j = i + 1 < k ? i + 1 : i - 1;
            if (j < 0) break;
            for (int d : {-1, 1}) {
                if (s[i] + d >= 1 && available.contains(s[i] + d) && s[j] - d >= 1 && s[j] - d <= hi + 2) {
                    s[i] += d;
                    s[j] -= d;
                    break;
                }
            }
        }
    return s;
}

int mismatches(const Template& t, const QVector<AlbumPhoto>& chunk) {
    int m = 0;
    for (int i = 0; i < chunk.size() && i < t.frames.size(); ++i) {
        const QString& o = t.frames[i].orientation;
        if (o != "any" && (o == "portrait") != chunk[i].portrait()) ++m;
    }
    return m;
}
}  // namespace

namespace {
AlbumPlan planOnce(QVector<AlbumPhoto> photos, const TemplateLibrary& lib, const DocSettings& s, const AlbumOptions& o) {
    AlbumPlan plan;
    if (photos.isEmpty()) return plan;
    if (o.byTime)
        std::stable_sort(photos.begin(), photos.end(), [](const AlbumPhoto& a, const AlbumPhoto& b) { return a.taken < b.taken; });

    // ---- templates of this album's size
    const QSizeF canvas = s.spread ? QSizeF(s.pageSizeMm.width() * 2, s.pageSizeMm.height()) : s.pageSizeMm;
    const double aspect = canvas.width() / canvas.height();
    double bestDiff = std::numeric_limits<double>::max();
    for (const Template* t : lib.query("album"))
        if (t->spread == s.spread) bestDiff = std::min(bestDiff, std::abs(std::log(t->aspect / aspect)));
    QMap<int, QVector<const Template*>> bySize;
    for (const Template* t : lib.query("album")) {
        const double diff = std::abs(std::log(t->aspect / aspect));
        if (t->spread != s.spread || t->imageCount == 0 || diff > std::log(1.15) || diff > bestDiff + 0.02) continue;
        if (t->tags.contains("bìa")) continue;
        bySize[t->imageCount] << t;
    }
    if (bySize.isEmpty()) return plan;
    QSet<int> available;
    for (auto it = bySize.cbegin(); it != bySize.cend(); ++it) available << it.key();
    const int lo = std::max(1, o.minPerSpread), hi = std::max(lo, o.maxPerSpread);

    // ---- chapters at pauses in shooting
    QVector<QVector<AlbumPhoto>> chapters{{}};
    for (int i = 0; i < photos.size(); ++i) {
        if (o.chapters && i > 0 && photos[i - 1].taken.isValid() && photos[i].taken.isValid() &&
            photos[i - 1].taken.secsTo(photos[i].taken) > qint64(o.chapterGapMinutes) * 60)
            chapters.append(QVector<AlbumPhoto>());
        chapters.last() << photos[i];
    }
    for (int c = int(chapters.size()) - 1; c > 0; --c)  // a chapter of one or two photos is not a chapter
        if (chapters[c].size() < 3) {
            chapters[c - 1] += chapters[c];
            chapters.remove(c);
        }

    // ---- segments: colour story, then the chapter's B&W
    QVector<Segment> segments;
    for (int c = 0; c < chapters.size(); ++c) {
        Segment colour{{}, c, false}, mono{{}, c, true};
        for (const auto& p : chapters[c]) (o.monoTogether && p.mono ? mono : colour).photos << p;
        if (!colour.photos.isEmpty()) segments << colour;
        if (!mono.photos.isEmpty()) segments << mono;
        AlbumChapter ch;
        ch.index = c;
        ch.start = chapters[c].first().taken;
        ch.end = chapters[c].last().taken;
        ch.photos = int(chapters[c].size());
        plan.chapters << ch;
    }

    // ---- how many photos per spread
    int heroes = 0;
    if (o.starHeroes)
        for (const auto& p : photos) heroes += p.rating >= o.heroStars && available.contains(1);
    const int rest = int(photos.size()) - heroes;
    double avg = averageFor(o.density);
    if (o.spreads > 0) avg = double(rest) / std::max(1, o.spreads - heroes);
    avg = std::clamp(avg, double(lo), double(hi));

    // ---- runs: fixed spreads (intro, heroes, chapter openers) and free runs to share out
    struct Chunk {
        QVector<AlbumPhoto> photos;
        int chapter;
        bool hero, mono, opener, free;
    };
    const QSet<int> openerSizes = [&] {
        QSet<int> out;
        for (auto it = bySize.cbegin(); it != bySize.cend(); ++it)
            for (const Template* t : it.value())
                if (t->tags.contains("chương")) out << it.key();
        return out;
    }();
    bool hasIntro = false;
    for (const Template* t : bySize.value(1)) hasIntro |= t->tags.contains("intro");
    QVector<Chunk> runs;
    int lastChapter = -1;
    for (const Segment& seg : segments) {
        bool firstOfChapter = seg.chapter != lastChapter;
        lastChapter = seg.chapter;
        QVector<AlbumPhoto> run;
        auto flush = [&] {
            if (run.isEmpty()) return;
            if (firstOfChapter && o.chapterOpeners && seg.chapter > 0 && !seg.mono) {
                int best = 0;  // the opener takes the biggest chapter layout that fits
                for (int k : openerSizes)
                    if (k <= run.size() && k >= lo && k <= hi && k > best) best = k;
                if (best > 0) {
                    runs.push_back({run.mid(0, best), seg.chapter, false, seg.mono, true, false});
                    run = run.mid(best);
                }
            }
            firstOfChapter = false;
            if (!run.isEmpty()) runs.push_back({run, seg.chapter, false, seg.mono, false, true});
            run.clear();
        };
        for (const auto& p : seg.photos) {
            if (o.starHeroes && p.rating >= o.heroStars && available.contains(1) && !seg.mono) {
                flush();
                runs.push_back({{p}, seg.chapter, true, false, false, false});
                firstOfChapter = false;
                continue;
            }
            run << p;
        }
        flush();
    }
    // the album opens on a single photo when an intro layout exists
    if (hasIntro && lo == 1 && !runs.isEmpty() && runs.first().photos.size() > 1) {
        Chunk intro{{runs.first().photos.first()}, runs.first().chapter, false, runs.first().mono, false, false};
        runs.first().photos.removeFirst();
        runs.insert(0, intro);
    }

    // a run too small for the minimum joins its neighbour in the same chapter (B&W then rejoins the colour story)
    for (int i = 0; i < runs.size(); ++i) {
        if (!runs[i].free || runs[i].photos.size() >= lo) continue;
        int j = -1;
        for (int d : {-1, 1})
            if (j < 0 && i + d >= 0 && i + d < runs.size() && runs[i + d].free && runs[i + d].chapter == runs[i].chapter) j = i + d;
        if (j < 0) continue;
        if (j < i) runs[j].photos += runs[i].photos;
        else runs[j].photos = runs[i].photos + runs[j].photos;
        runs[j].mono = runs[j].mono && runs[i].mono;
        runs.remove(i);
        i = -1;
    }

    // ---- share the spreads out over the free runs
    int fixed = 0, freePhotos = 0, freeRuns = 0;
    for (const auto& r : runs) {
        if (r.free) {
            freePhotos += int(r.photos.size());
            ++freeRuns;
        } else {
            ++fixed;
        }
    }
    QVector<int> ks;
    if (o.spreads > 0) {
        const int budget = std::clamp(o.spreads - fixed, freeRuns, std::max(freeRuns, freePhotos));
        QVector<QPair<double, int>> rema;
        int given = 0;
        for (int i = 0; i < runs.size(); ++i) {
            if (!runs[i].free) {
                ks << 0;
                continue;
            }
            const double exact = double(runs[i].photos.size()) * budget / std::max(1, freePhotos);
            int k = std::clamp(int(exact), 1, int(runs[i].photos.size()));
            ks << k;
            given += k;
            rema.push_back({exact - k, i});
        }
        std::sort(rema.begin(), rema.end(), [](auto a, auto b) { return a.first > b.first; });
        for (int j = 0; given < budget && j < rema.size(); ++j) {
            const int i = rema[j].second;
            if (ks[i] < runs[i].photos.size()) {
                ++ks[i];
                ++given;
            }
        }
    } else {
        for (const auto& r : runs) ks << (r.free ? std::max(1, int(std::lround(r.photos.size() / avg))) : 0);
    }
    QVector<Chunk> chunks;
    for (int i = 0; i < runs.size(); ++i) {
        if (!runs[i].free) {
            chunks << runs[i];
            continue;
        }
        int pos = 0;
        for (int size : rhythmSizes(int(runs[i].photos.size()), ks[i], lo, hi, available)) {
            chunks.push_back({runs[i].photos.mid(pos, size), runs[i].chapter, false, runs[i].mono, false, true});
            pos += size;
        }
    }

    // ---- pick a layout for every chunk
    QHash<QString, int> used;
    QStringList recent;
    for (int ci = 0; ci < chunks.size(); ++ci) {
        Chunk& c = chunks[ci];
        int size = int(c.photos.size());
        if (!available.contains(size)) {  // last resort: split into sizes that exist
            int alt = size;
            while (alt > 1 && !available.contains(alt)) --alt;
            if (alt < size && alt >= 1) {
                Chunk tail{c.photos.mid(alt), c.chapter, false, c.mono, false};
                c.photos.resize(alt);
                chunks.insert(ci + 1, tail);
                size = alt;
            }
        }
        const bool first = plan.spreads.isEmpty(), last = ci + 1 == chunks.size();
        const Template* chosen = nullptr;
        int bestScore = std::numeric_limits<int>::max();
        for (const Template* t : bySize.value(size)) {
            const bool intro = t->tags.contains("intro"), end = t->tags.contains("kết"), chapter = t->tags.contains("chương");
            int score = mismatches(*t, c.photos) * 10 + used.value(t->id) * 3;
            if (recent.contains(t->id)) score += 40 - 8 * int(recent.size() - recent.lastIndexOf(t->id));
            if (first) score += intro ? -50 : 20;
            else if (intro) score += 60;
            if (end) score += last ? -30 : 60;
            if (c.opener) score += chapter ? -50 : 30;
            else if (chapter) score += 25;
            if (c.hero && size == 1 && !c.photos.first().portrait() && t->tags.contains("panorama")) score -= 8;
            if (score < bestScore || (score == bestScore && chosen && t->id < chosen->id)) {
                bestScore = score;
                chosen = t;
            }
        }
        if (!chosen) continue;
        PlannedSpread sp;
        sp.templateId = chosen->id;
        for (const auto& p : c.photos) sp.images << p.path;
        sp.chapter = c.chapter;
        sp.hero = c.hero;
        sp.mono = c.mono;
        used[chosen->id] += 1;
        recent << chosen->id;
        if (recent.size() > 4) recent.removeFirst();
        plan.spreads << sp;
    }

    // ---- summary
    plan.minPer = std::numeric_limits<int>::max();
    for (int i = 0; i < plan.spreads.size(); ++i) {
        const int n = int(plan.spreads[i].images.size());
        plan.minPer = std::min(plan.minPer, n);
        plan.maxPer = std::max(plan.maxPer, n);
        AlbumChapter& ch = plan.chapters[plan.spreads[i].chapter];
        if (ch.spreads++ == 0) ch.firstSpread = i;
    }
    if (plan.spreads.isEmpty()) plan.minPer = 0;
    return plan;
}

}  // namespace

AlbumPlan planAlbumSmart(QVector<AlbumPhoto> photos, const TemplateLibrary& lib, const DocSettings& s, const AlbumOptions& o) {
    AlbumPlan plan = planOnce(photos, lib, s, o);
    if (o.spreads <= 0) return plan;
    // Too many spreads for the requested count: give up the extras one by one, and say so.
    AlbumOptions r = o;
    const struct { bool AlbumOptions::*flag; const char* note; } steps[] = {
        {&AlbumOptions::chapterOpeners, "Bỏ trang mở chương"},
        {&AlbumOptions::monoTogether, "Không tách riêng ảnh trắng đen"},
        {&AlbumOptions::starHeroes, "Ảnh nhiều sao không chiếm trang riêng"},
        {&AlbumOptions::chapters, "Không chia chương"}};
    QStringList notes;
    for (const auto& step : steps) {
        if (plan.spreads.size() <= o.spreads + 1 || !(r.*step.flag)) continue;
        r.*step.flag = false;
        notes << QString::fromUtf8(step.note);
        plan = planOnce(photos, lib, s, r);
    }
    plan.notes = notes;
    return plan;
}

QVector<const Template*> suggestLayouts(const TemplateLibrary& lib, const Document& d, int page, const QVector<bool>& portraits, int max) {
    QVector<const Template*> out;
    if (page < 0 || page >= d.pages.size()) return out;
    int photos = 0;
    for (const auto& e : d.pages[page].elements)
        if (auto* im = std::get_if<ImageElement>(&e.data); im && !im->path.isEmpty()) ++photos;
    if (photos == 0) return out;
    const QString kind = d.settings.kind == DocKind::Album ? "album" : d.settings.kind == DocKind::Social ? "social" : "collage";
    const QSizeF c = d.canvasSizeMm();
    const double aspect = c.width() / c.height();
    QVector<QPair<int, const Template*>> scored;
    for (const Template* t : lib.query(kind)) {
        if (t->imageCount != photos || t->spread != d.settings.spread || t->tags.contains("bìa")) continue;
        if (std::abs(std::log(t->aspect / aspect)) > std::log(1.04)) continue;
        int m = 0;
        for (int i = 0; i < portraits.size() && i < t->frames.size(); ++i) {
            const QString& o = t->frames[i].orientation;
            if (o != "any" && (o == "portrait") != portraits[i]) ++m;
        }
        scored.push_back({m, t});
    }
    std::stable_sort(scored.begin(), scored.end(), [](auto a, auto b) { return a.first < b.first; });
    QVector<const Template*> ranked;
    for (const auto& s : scored) ranked << s.second;
    ranked = interleaveByLayout(ranked);
    std::stable_sort(ranked.begin(), ranked.end(), [&](const Template* a, const Template* b) {  // keep the good matches first
        auto score = [&](const Template* t) {
            for (const auto& s : scored) if (s.second == t) return s.first;
            return 99;
        };
        return score(a) < score(b);
    });
    for (const Template* t : ranked) {
        if (out.size() >= max) break;
        out << t;
    }
    return out;
}

}  // namespace ni
