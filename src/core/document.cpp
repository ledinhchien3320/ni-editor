#include "document.h"
#include <QUuid>

namespace ni {

QSizeF Document::canvasSizeMm() const {
    const QSizeF s = settings.pageSizeMm;
    return settings.spread ? QSizeF(s.width() * 2, s.height()) : s;
}

Element* Document::findElement(int page, const QString& id) {
    if (page < 0 || page >= pages.size()) return nullptr;
    for (auto& e : pages[page].elements)
        if (e.id == id) return &e;
    return nullptr;
}

QString newId() { return QUuid::createUuid().toString(QUuid::WithoutBraces); }

}  // namespace ni
