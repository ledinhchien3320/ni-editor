#pragma once
#include <QStringList>
#include <QVector>
#include "document.h"
#include "image_source.h"
#include "template.h"

namespace ni {

struct PagePlan {
    QString templateId;
    QStringList images;
};

// Keeps image order; starts with an `intro` template; chunk sizes vary between 1 and maxPerSpread;
// a single landscape image prefers a `panorama` template; templates best matching the chunk's
// orientations are chosen, never the same template twice in a row.
QVector<PagePlan> planAlbum(const QVector<ImageInfo>& images, const TemplateLibrary&, const DocSettings&, int maxPerSpread = 4);

}  // namespace ni
