#include "template.h"
#include <cmath>
#include <QtMath>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>
#include <algorithm>
#include "crop.h"
#include "document_json.h"
#include "face_detector.h"

namespace ni {

namespace {
// A turned element is judged by the box it covers once turned (box units: width = aspect, height = 1).
QRectF turnedBounds(const QRectF& r, double rotationDeg, double aspect) {
    const double a = qDegreesToRadians(rotationDeg), c = std::abs(std::cos(a)), s = std::abs(std::sin(a));
    const double w = r.width() * aspect, h = r.height();
    const double bw = w * c + h * s, bh = w * s + h * c;
    const QPointF ctr = r.center();
    return QRectF(ctr.x() - bw / aspect / 2, ctr.y() - bh / 2, bw / aspect, bh);
}
bool readRect(const QJsonValue& v, QRectF* out, QString* error, double rotationDeg = 0, double aspect = 1) {
    const auto a = v.toArray();
    if (a.size() != 4) {
        if (error) *error = QStringLiteral("rect phải có 4 số");
        return false;
    }
    const QRectF r(a[0].toDouble(), a[1].toDouble(), a[2].toDouble(), a[3].toDouble());
    if (rotationDeg != 0 && r.width() > 0 && r.height() > 0) {
        const QRectF b = turnedBounds(r, rotationDeg, std::max(0.01, aspect));
        constexpr double tol = 1e-3;
        if (b.left() < -tol || b.top() < -tol || b.right() > 1 + tol || b.bottom() > 1 + tol) {
            if (error) *error = QStringLiteral("chữ xoay nằm ngoài khung");
            return false;
        }
        *out = r;
        return true;
    }
    const double eps = 1e-6;
    if (r.width() <= 0 || r.height() <= 0 || r.left() < -eps || r.top() < -eps || r.right() > 1 + eps || r.bottom() > 1 + eps) {
        if (error) *error = QStringLiteral("rect nằm ngoài khoảng 0–1");
        return false;
    }
    *out = r;
    return true;
}
QJsonArray rectJson(const QRectF& r) { return {r.x(), r.y(), r.width(), r.height()}; }
QRectF scaleRect(const QRectF& n, const QRectF& box) {
    return QRectF(box.x() + n.x() * box.width(), box.y() + n.y() * box.height(), n.width() * box.width(), n.height() * box.height());
}
double ptFromMm(double mm) { return mm / ptToMm(1.0); }

Element makeText(const TemplateText& t, const QRectF& box, double refHeightMm) {
    Element e;
    e.id = newId();
    e.kind = ElementKind::Text;
    e.rectMm = scaleRect(t.rect, box);
    e.rotationDeg = t.rotation;
    TextElement te;
    te.text = t.text;
    te.style = t.style;
    te.style.sizePt = ptFromMm(t.sizeRel * refHeightMm);
    if (t.outlineRel > 0) te.style.outlineWidthMm = t.outlineRel * e.rectMm.height() / t.rect.height();
    e.data = te;
    return e;
}
Element makeDeco(const TemplateDeco& d, const QRectF& box) {
    Element e;
    e.id = newId();
    e.kind = ElementKind::Decoration;
    e.rectMm = scaleRect(d.rect, box);
    e.rotationDeg = d.rotation;
    e.data = DecorationElement{d.svg, d.tint};
    return e;
}
QString orientationOf(const QSizeF& s) {
    const double a = s.width() / s.height();
    if (a < 0.9) return QStringLiteral("portrait");
    if (a > 1.1) return QStringLiteral("landscape");
    return QStringLiteral("any");
}
QString kindFor(DocKind k) {
    switch (k) {
        case DocKind::Album: return "album";
        case DocKind::Social: return "social";
        default: return "collage";
    }
}
}  // namespace

std::optional<Template> parseTemplate(const QJsonObject& o, QString* error) {
    Template t;
    t.id = o["id"].toString();
    t.kind = o["kind"].toString();
    if (t.id.isEmpty() || !QStringList({"text", "collage", "social", "album"}).contains(t.kind)) {
        if (error) *error = QStringLiteral("Mẫu thiếu id hoặc loại không hợp lệ");
        return std::nullopt;
    }
    t.name = o["name"].toString(t.id);
    for (const auto& v : o["tags"].toArray()) t.tags << v.toString();
    t.aspect = o["aspect"].toDouble(1.0);
    t.spread = o["spread"].toBool();
    t.userMade = o["userMade"].toBool();
    const auto bg = o["background"].toObject();
    const QString bk = bg["kind"].toString("color");
    t.background.kind = bk == "texture" ? Background::Texture : bk == "blurredImage" ? Background::BlurredImage : Background::Color;
    t.background.color = colorFromString(bg["color"].toString("#ffffffff"));
    t.background.textureId = bg["textureId"].toString();
    QString err;
    for (const auto& v : o["slots"].toArray()) {
        const auto so = v.toObject();
        TemplateFrame f;
        if (!readRect(so["rect"], &f.rect, &err)) {
            if (error) *error = t.id + ": " + err;
            return std::nullopt;
        }
        f.orientation = so["orientation"].toString("any");
        f.rotation = so["rotation"].toDouble();
        f.cornerRadius = so["cornerRadius"].toDouble();
        f.border = so["border"].toDouble();
        f.borderColor = colorFromString(so["borderColor"].toString("#ffffffff"));
        t.frames.append(f);
    }
    for (const auto& v : o["texts"].toArray()) {
        const auto to = v.toObject();
        TemplateText x;
        if (!readRect(to["rect"], &x.rect, &err, to["rotation"].toDouble(), t.aspect)) {
            if (error) *error = t.id + ": " + err;
            return std::nullopt;
        }
        x.rotation = to["rotation"].toDouble();
        x.text = to["text"].toString();
        const auto so = to["style"].toObject();
        x.style = textStyleFromJson(so);
        x.sizeRel = so["sizeRel"].toDouble(0.05);
        x.outlineRel = so["outlineRel"].toDouble();
        t.texts.append(x);
    }
    for (const auto& v : o["decorations"].toArray()) {
        const auto d = v.toObject();
        TemplateDeco x;
        if (!readRect(d["rect"], &x.rect, &err)) {
            if (error) *error = t.id + ": " + err;
            return std::nullopt;
        }
        x.svg = d["svg"].toString();
        x.rotation = d["rotation"].toDouble();
        x.tint = colorFromString(d["tint"].toString());
        t.decorations.append(x);
    }
    t.imageCount = o.contains("imageCount") ? o["imageCount"].toInt() : int(t.frames.size());
    return t;
}

QJsonObject templateToJson(const Template& t) {
    QJsonArray frameArr, texts, decos;
    for (const auto& f : t.frames)
        frameArr.append(QJsonObject{{"rect", rectJson(f.rect)}, {"orientation", f.orientation}, {"rotation", f.rotation},
                                 {"cornerRadius", f.cornerRadius}, {"border", f.border}, {"borderColor", colorToString(f.borderColor)}});
    for (const auto& x : t.texts) {
        QJsonObject style = textStyleToJson(x.style);
        style.remove("size");
        style["sizeRel"] = x.sizeRel;
        if (x.outlineRel > 0) style["outlineRel"] = x.outlineRel;
        texts.append(QJsonObject{{"rect", rectJson(x.rect)}, {"rotation", x.rotation}, {"text", x.text}, {"style", style}});
    }
    for (const auto& d : t.decorations)
        decos.append(QJsonObject{{"svg", d.svg}, {"rect", rectJson(d.rect)}, {"rotation", d.rotation}, {"tint", colorToString(d.tint)}});
    const QString bk = t.background.kind == Background::Texture ? "texture" : t.background.kind == Background::BlurredImage ? "blurredImage" : "color";
    return {{"id", t.id}, {"kind", t.kind}, {"name", t.name}, {"tags", QJsonArray::fromStringList(t.tags)},
            {"aspect", t.aspect}, {"spread", t.spread}, {"imageCount", t.imageCount}, {"userMade", t.userMade},
            {"background", QJsonObject{{"kind", bk}, {"color", colorToString(t.background.color)}, {"textureId", t.background.textureId}}},
            {"slots", frameArr}, {"texts", texts}, {"decorations", decos}};
}

int TemplateLibrary::loadDir(const QString& dir, QStringList* errors) {
    int n = 0;
    QDirIterator it(dir, {"*.json"}, QDir::Files, QDirIterator::Subdirectories);
    QStringList files;
    while (it.hasNext()) files << it.next();
    files.sort();
    for (const QString& path : files) {
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) continue;
        QJsonParseError pe;
        const auto doc = QJsonDocument::fromJson(f.readAll(), &pe);
        if (!doc.isObject()) {
            if (errors) *errors << path + ": " + pe.errorString();
            continue;
        }
        QString err;
        auto t = parseTemplate(doc.object(), &err);
        if (!t) {
            if (errors) *errors << path + ": " + err;
            continue;
        }
        add(*t);
        ++n;
    }
    return n;
}

void TemplateLibrary::add(const Template& t) {
    for (auto& existing : m_templates)
        if (existing.id == t.id) { existing = t; return; }
    m_templates.push_back(t);
}

QVector<const Template*> TemplateLibrary::query(const QString& kind, std::optional<int> imageCount, std::optional<double> aspect) const {
    QVector<const Template*> out;
    for (const auto& t : m_templates)
        if (t.kind == kind && (!imageCount || t.imageCount == *imageCount)) out.append(&t);
    if (aspect && *aspect > 0) {
        auto mismatch = [&](const Template* t) { return std::abs(std::log(t->aspect / *aspect)); };
        const double tol = std::log(1.15);
        std::stable_sort(out.begin(), out.end(), [&](const Template* a, const Template* b) {
            const bool ia = mismatch(a) <= tol, ib = mismatch(b) <= tol;
            if (ia != ib) return ia;
            return ia ? mismatch(a) < mismatch(b) : false;
        });
    }
    return out;
}

const Template* TemplateLibrary::byId(const QString& id) const {
    for (const auto& t : m_templates)
        if (t.id == id) return &t;
    return nullptr;
}

void applyTemplate(Page& page, const DocSettings& s, const Template& t, const QStringList& imagePaths, ImageProvider& prov,
                   FaceDetector* faces) {
    const QSizeF canvas = s.spread ? QSizeF(s.pageSizeMm.width() * 2, s.pageSizeMm.height()) : s.pageSizeMm;
    const QRectF box(QPointF(0, 0), canvas);
    page.elements.clear();
    page.background = t.background;

    // Assign images: portrait images to portrait frames first, then landscape to landscape, then the rest in order.
    QVector<QString> assigned(t.frames.size());
    QVector<bool> used(imagePaths.size(), false);
    QVector<ImageInfo> infos;
    for (const auto& p : imagePaths) infos.append(prov.info(p));
    for (const QString orient : {QStringLiteral("portrait"), QStringLiteral("landscape")}) {
        for (int f = 0; f < t.frames.size(); ++f) {
            if (t.frames[f].orientation != orient || !assigned[f].isEmpty()) continue;
            for (int i = 0; i < imagePaths.size(); ++i) {
                if (used[i] || !infos[i].exists) continue;
                const bool portrait = infos[i].portrait();
                if ((orient == "portrait") == portrait) {
                    assigned[f] = imagePaths[i];
                    used[i] = true;
                    break;
                }
            }
        }
    }
    for (int f = 0; f < t.frames.size(); ++f) {
        if (!assigned[f].isEmpty()) continue;
        for (int i = 0; i < imagePaths.size(); ++i)
            if (!used[i]) { assigned[f] = imagePaths[i]; used[i] = true; break; }
    }

    for (int f = 0; f < t.frames.size(); ++f) {
        const auto& fr = t.frames[f];
        Element e;
        e.id = newId();
        e.kind = ElementKind::Image;
        e.rectMm = scaleRect(fr.rect, box);
        e.rotationDeg = fr.rotation;
        ImageElement ie;
        ie.path = assigned[f];
        const double shortSide = std::min(e.rectMm.width(), e.rectMm.height());
        ie.cornerRadiusMm = fr.cornerRadius * shortSide;
        ie.borderMm = fr.border * shortSide;
        ie.borderColor = fr.borderColor;
        if (!ie.path.isEmpty()) {
            const ImageInfo inf = prov.info(ie.path);
            QPointF focus(0.5, 0.4);
            if (faces) focus = focusPoint(faces->detect(prov.proxy(ie.path, 1024)));
            if (inf.exists) ie.crop = autoFill(inf.sizePx, e.rectMm.size(), focus);
        }
        e.data = ie;
        page.elements.append(e);
    }
    for (const auto& d : t.decorations) page.elements.append(makeDeco(d, box));
    for (const auto& x : t.texts) page.elements.append(makeText(x, box, canvas.height()));
}

QVector<Element> placeTextDecor(const Template& t, const QRectF& target, double) {
    QVector<Element> out;
    const QString group = newId();
    for (const auto& d : t.decorations) {
        Element e = makeDeco(d, target);
        e.groupId = group;
        out.append(e);
    }
    for (const auto& x : t.texts) {
        Element e = makeText(x, target, target.height());
        e.groupId = group;
        out.append(e);
    }
    return out;
}

Template templateFromPage(const Page& page, const DocSettings& s, const QString& name) {
    const QSizeF canvas = s.spread ? QSizeF(s.pageSizeMm.width() * 2, s.pageSizeMm.height()) : s.pageSizeMm;
    auto norm = [&](const QRectF& r) {
        QRectF n(r.x() / canvas.width(), r.y() / canvas.height(), r.width() / canvas.width(), r.height() / canvas.height());
        return n.intersected(QRectF(0, 0, 1, 1));
    };
    Template t;
    t.id = "user-" + newId();
    t.kind = kindFor(s.kind);
    t.name = name;
    t.aspect = canvas.width() / canvas.height();
    t.spread = s.spread;
    t.userMade = true;
    t.background = page.background;
    if (t.background.kind == Background::BlurredImage) t.background.kind = Background::Color;
    t.background.imagePath.clear();
    for (const auto& e : page.elements) {
        if (e.hidden) continue;
        const QRectF n = norm(e.rectMm);
        if (n.isEmpty()) continue;
        if (auto* ie = std::get_if<ImageElement>(&e.data)) {
            TemplateFrame f;
            f.rect = n;
            f.orientation = orientationOf(e.rectMm.size());
            f.rotation = e.rotationDeg;
            const double shortSide = std::min(e.rectMm.width(), e.rectMm.height());
            f.cornerRadius = ie->cornerRadiusMm / shortSide;
            f.border = ie->borderMm / shortSide;
            f.borderColor = ie->borderColor;
            t.frames.append(f);
        } else if (auto* te = std::get_if<TextElement>(&e.data)) {
            TemplateText x;
            x.rect = n;
            x.rotation = e.rotationDeg;
            x.text = te->text;
            x.style = te->style;
            x.sizeRel = ptToMm(te->style.sizePt) / canvas.height();
            t.texts.append(x);
        } else if (auto* de = std::get_if<DecorationElement>(&e.data)) {
            t.decorations.append(TemplateDeco{de->svgId, n, e.rotationDeg, de->tint});
        }
    }
    t.imageCount = t.frames.size();
    return t;
}

QString userTemplateDir() { return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/templates"; }

bool saveUserTemplate(const Template& t, QString* error) {
    QDir().mkpath(userTemplateDir());
    QSaveFile f(userTemplateDir() + "/" + t.id + ".json");
    if (!f.open(QIODevice::WriteOnly)) {
        if (error) *error = f.errorString();
        return false;
    }
    f.write(QJsonDocument(templateToJson(t)).toJson());
    if (!f.commit()) {
        if (error) *error = f.errorString();
        return false;
    }
    return true;
}

QString layoutSignature(const Template& t) {
    QStringList parts{QString::number(qRound(std::log(std::max(0.05, t.aspect)) * 2))};
    for (const auto& x : t.texts) {
        const char al = x.style.align & Qt::AlignLeft ? 'L' : x.style.align & Qt::AlignRight ? 'R' : 'C';
        parts << QStringLiteral("%1%2.%3.%4%5%6").arg(al).arg(qRound(x.rect.x() * 4)).arg(qRound(x.rect.y() * 4)).arg(qRound(x.rect.width() * 4))
                     .arg(x.rotation != 0 ? "r" : "").arg(x.style.outline ? "o" : "");
    }
    parts << QString::number(t.decorations.size());
    return parts.join('|');
}

QVector<const Template*> interleaveByLayout(const QVector<const Template*>& in) {
    QStringList order;
    QHash<QString, QVector<const Template*>> buckets;
    for (const Template* t : in) {
        const QString s = layoutSignature(*t);
        if (!buckets.contains(s)) order << s;
        buckets[s] << t;
    }
    QVector<const Template*> out;
    out.reserve(in.size());
    for (int round = 0; out.size() < in.size(); ++round)
        for (const QString& s : order)
            if (round < buckets[s].size()) out << buckets[s][round];
    return out;
}

}  // namespace ni
