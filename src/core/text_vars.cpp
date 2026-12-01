#include "text_vars.h"
#include <QRegularExpression>

namespace ni {

namespace {
QString initialOf(const QString& name) {
    const QStringList words = name.split(' ', Qt::SkipEmptyParts);
    if (words.isEmpty()) return {};
    return words.last().left(1).toUpper();
}
const QRegularExpression& varRe() {
    static const QRegularExpression re(QStringLiteral("\\{\\{(\\w+)\\}\\}"));
    return re;
}
}  // namespace

QString normalizeInput(const QString& in) {
    QStringList lines = in.normalized(QString::NormalizationForm_C).split('\n');
    for (auto& l : lines) {
        int end = l.size();
        while (end > 0 && l.at(end - 1).isSpace()) --end;
        l.truncate(end);
    }
    return lines.join('\n');
}

QString resolveVars(const QString& text, const CoupleInfo& c) {
    auto val = [&](const QString& name, bool* known) -> QString {
        *known = true;
        if (name == "bride") return c.bride.isEmpty() ? QStringLiteral("Tên cô dâu") : c.bride;
        if (name == "groom") return c.groom.isEmpty() ? QStringLiteral("Tên chú rể") : c.groom;
        if (name == "date") return c.date.isEmpty() ? QStringLiteral("Ngày cưới") : c.date;
        if (name == "venue") return c.venue.isEmpty() ? QStringLiteral("Địa điểm") : c.venue;
        if (name == "studio") return c.studio;
        if (name == "set") return c.brandSet;
        if (name == "brideInitial") return c.bride.trimmed().isEmpty() ? QStringLiteral("A") : initialOf(c.bride);
        if (name == "groomInitial") return c.groom.trimmed().isEmpty() ? QStringLiteral("B") : initialOf(c.groom);
        *known = false;
        return {};
    };
    QString out;
    int last = 0;
    auto it = varRe().globalMatch(text);
    while (it.hasNext()) {
        auto m = it.next();
        bool known = false;
        const QString v = val(m.captured(1), &known);
        out += text.mid(last, m.capturedStart() - last);
        out += known ? v : m.captured(0);
        last = m.capturedEnd();
    }
    out += text.mid(last);
    return out;
}

QStringList usedVars(const QString& text) {
    QStringList out;
    auto it = varRe().globalMatch(text);
    while (it.hasNext()) {
        const QString n = it.next().captured(1);
        if (!out.contains(n)) out << n;
    }
    return out;
}

}  // namespace ni
