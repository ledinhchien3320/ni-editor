#include "text_fold.h"
#include <QStringList>

namespace ni {

QString foldText(const QString& s) {
    const QString d = s.normalized(QString::NormalizationForm_D);
    QString out;
    out.reserve(d.size());
    for (QChar c : d) {
        if (c.category() == QChar::Mark_NonSpacing) continue;
        if (c == QChar(0x0110) || c == QChar(0x0111)) c = 'd';
        out += c.toLower();
    }
    return out.simplified();
}

bool foldedMatch(const QString& text, const QString& query) {
    const QString hay = foldText(text);
    for (const QString& w : foldText(query).split(' ', Qt::SkipEmptyParts))
        if (!hay.contains(w)) return false;
    return true;
}

}  // namespace ni
