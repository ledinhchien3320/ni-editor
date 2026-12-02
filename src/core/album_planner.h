#pragma once
#include <QDateTime>
#include <QSize>
#include <QStringList>
#include <QVector>
#include "document.h"
#include "template.h"

namespace ni {

struct AlbumPhoto {
    QString path;
    QSize sizePx;
    QDateTime taken;
    int rating = 0;     // stars
    bool mono = false;  // black & white
    bool portrait() const { return sizePx.height() > sizePx.width(); }
};

// Size (EXIF-oriented), capture time, stars and B&W from the file; reads a small thumbnail only.
AlbumPhoto loadAlbumPhoto(const QString& path);

enum class AlbumDensity { Airy, Balanced, Dense };

struct AlbumOptions {
    int spreads = 0;             // 0 = from density
    int minPerSpread = 1;
    int maxPerSpread = 8;
    AlbumDensity density = AlbumDensity::Balanced;
    bool byTime = true;          // order by capture time (else keep the given order)
    bool chapters = true;        // a new chapter after a pause in shooting
    int chapterGapMinutes = 25;
    bool monoTogether = true;    // B&W photos get their own spreads at the end of their chapter
    bool starHeroes = true;      // starred photos get a spread to themselves
    int heroStars = 4;
    bool chapterOpeners = true;  // a chapter starts on a chapter layout (with its title) when one fits
};

struct PlannedSpread {
    QString templateId;
    QStringList images;
    int chapter = 0;
    bool hero = false;
    bool mono = false;
};

struct AlbumChapter {
    int index = 0;
    QDateTime start, end;
    int photos = 0;
    int firstSpread = 0;
    int spreads = 0;
};

struct AlbumPlan {
    QVector<PlannedSpread> spreads;
    QVector<AlbumChapter> chapters;
    int minPer = 0, maxPer = 0;
    QStringList notes;  // what was relaxed to reach the requested number of spreads
};

// Story-aware album layout: time order, chapters at pauses, B&W kept together, starred photos as hero spreads,
// a breathing rhythm of busy and quiet spreads, and no layout twice in a row. Uses only templates of the
// album's size and page mode. Deterministic.
AlbumPlan planAlbumSmart(QVector<AlbumPhoto> photos, const TemplateLibrary&, const DocSettings&, const AlbumOptions& = {});

// Layouts for this page with exactly as many frames as it has photos (same kind, size and page mode), best
// orientation match first, alternating compositions. `portraits[i]` describes the i-th photo on the page.
QVector<const Template*> suggestLayouts(const TemplateLibrary&, const Document&, int page, const QVector<bool>& portraits, int max);

}  // namespace ni
