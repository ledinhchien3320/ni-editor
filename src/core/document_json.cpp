#include "document_json.h"
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <functional>

namespace ni {

namespace {

QJsonArray rectToJson(const QRectF& r) { return {r.x(), r.y(), r.width(), r.height()}; }
QRectF rectFromJson(const QJsonValue& v) {
    auto a = v.toArray();
    return a.size() == 4 ? QRectF(a[0].toDouble(), a[1].toDouble(), a[2].toDouble(), a[3].toDouble()) : QRectF();
}
QJsonArray pointToJson(const QPointF& p) { return {p.x(), p.y()}; }
QPointF pointFromJson(const QJsonValue& v, QPointF def = {}) {
    auto a = v.toArray();
    return a.size() == 2 ? QPointF(a[0].toDouble(), a[1].toDouble()) : def;
}

QString kindToString(DocKind k) {
    switch (k) {
        case DocKind::PhotoDecor: return "photodecor";
        case DocKind::Collage: return "collage";
        case DocKind::Social: return "social";
        case DocKind::Album: return "album";
    }
    return "collage";
}
DocKind kindFromString(const QString& s) {
    if (s == "photodecor") return DocKind::PhotoDecor;
    if (s == "social") return DocKind::Social;
    if (s == "album") return DocKind::Album;
    return DocKind::Collage;
}

struct PathCtx {
    QDir base;  // folder of the .nidesign file (for relative paths)
    bool hasBase = false;
};

QJsonValue pathToJson(const QString& p, const PathCtx& ctx) {
    if (p.isEmpty()) return QJsonValue(QString());
    QJsonObject o{{"abs", p}};
    if (ctx.hasBase) o["rel"] = ctx.base.relativeFilePath(p);
    return o;
}
QString pathFromJson(const QJsonValue& v, const PathCtx& ctx) {
    if (v.isString()) return v.toString();
    auto o = v.toObject();
    const QString abs = o["abs"].toString();
    if (abs.isEmpty() || QFileInfo::exists(abs)) return abs;
    if (ctx.hasBase && o.contains("rel")) {
        const QString rel = QDir::cleanPath(ctx.base.absoluteFilePath(o["rel"].toString()));
        if (QFileInfo::exists(rel)) return rel;
    }
    return abs;
}

QJsonObject cropToJson(const CropState& c) {
    return {{"scale", c.scale}, {"center", pointToJson(c.center)}, {"rotation", c.rotationDeg},
            {"flipH", c.flipH}, {"flipV", c.flipV}, {"userAdjusted", c.userAdjusted}};
}
CropState cropFromJson(const QJsonObject& o) {
    CropState c;
    c.scale = o["scale"].toDouble(1.0);
    c.center = pointFromJson(o["center"], QPointF(0.5, 0.5));
    c.rotationDeg = o["rotation"].toDouble();
    c.flipH = o["flipH"].toBool();
    c.flipV = o["flipV"].toBool();
    c.userAdjusted = o["userAdjusted"].toBool();
    return c;
}

QJsonObject elementToJson(const Element& e, const PathCtx& ctx) {
    QJsonObject o{{"id", e.id}, {"rect", rectToJson(e.rectMm)}, {"rotation", e.rotationDeg},
                  {"opacity", e.opacity}, {"locked", e.locked}, {"hidden", e.hidden}, {"group", e.groupId}};
    if (!e.name.isEmpty()) o["name"] = e.name;
    if (auto* im = std::get_if<ImageElement>(&e.data)) {
        o["kind"] = "image";
        o["path"] = pathToJson(im->path, ctx);
        o["crop"] = cropToJson(im->crop);
        o["cornerRadius"] = im->cornerRadiusMm;
        o["border"] = im->borderMm;
        o["borderColor"] = colorToString(im->borderColor);
    } else if (auto* t = std::get_if<TextElement>(&e.data)) {
        o["kind"] = "text";
        o["text"] = t->text;
        o["style"] = textStyleToJson(t->style);
    } else if (auto* d = std::get_if<DecorationElement>(&e.data)) {
        o["kind"] = "decoration";
        o["svg"] = d->svgId;
        o["tint"] = colorToString(d->tint);
    }
    return o;
}

Element elementFromJson(const QJsonObject& o, const PathCtx& ctx) {
    Element e;
    e.id = o["id"].toString();
    e.rectMm = rectFromJson(o["rect"]);
    e.rotationDeg = o["rotation"].toDouble();
    e.opacity = o["opacity"].toDouble(1.0);
    e.locked = o["locked"].toBool();
    e.hidden = o["hidden"].toBool();
    e.groupId = o["group"].toString();
    e.name = o["name"].toString();
    const QString k = o["kind"].toString();
    if (k == "text") {
        e.kind = ElementKind::Text;
        e.data = TextElement{o["text"].toString(), textStyleFromJson(o["style"].toObject())};
    } else if (k == "decoration") {
        e.kind = ElementKind::Decoration;
        e.data = DecorationElement{o["svg"].toString(), colorFromString(o["tint"].toString())};
    } else {
        e.kind = ElementKind::Image;
        ImageElement im;
        im.path = pathFromJson(o["path"], ctx);
        im.crop = cropFromJson(o["crop"].toObject());
        im.cornerRadiusMm = o["cornerRadius"].toDouble();
        im.borderMm = o["border"].toDouble();
        im.borderColor = colorFromString(o["borderColor"].toString("#ffffffff"));
        e.data = im;
    }
    return e;
}

QString bgKindToString(Background::Kind k) {
    return k == Background::BlurredImage ? "blurredImage" : k == Background::Texture ? "texture" : "color";
}
Background::Kind bgKindFromString(const QString& s) {
    return s == "blurredImage" ? Background::BlurredImage : s == "texture" ? Background::Texture : Background::Color;
}

QJsonObject toJsonCtx(const Document& d, const PathCtx& ctx) {
    QJsonObject settings{{"kind", kindToString(d.settings.kind)},
                         {"pageSize", QJsonArray{d.settings.pageSizeMm.width(), d.settings.pageSizeMm.height()}},
                         {"spread", d.settings.spread},
                         {"bleed", d.settings.bleedMm},
                         {"safeMargin", d.settings.safeMarginMm},
                         {"dpi", d.settings.dpi}};
    QJsonArray pages;
    for (const auto& p : d.pages) {
        QJsonArray els;
        for (const auto& e : p.elements) els.append(elementToJson(e, ctx));
        QJsonObject bg{{"kind", bgKindToString(p.background.kind)},
                       {"color", colorToString(p.background.color)},
                       {"image", pathToJson(p.background.imagePath, ctx)},
                       {"texture", p.background.textureId},
                       {"blur", p.background.blurRadiusMm}};
        pages.append(QJsonObject{{"id", p.id}, {"background", bg}, {"elements", els}});
    }
    QJsonArray pool;
    for (const QString& p : d.photoPool) pool.append(pathToJson(p, ctx));
    return {{"format", "nidesign"},
            {"version", 1},
            {"photoPool", pool},
            {"settings", settings},
            {"couple", QJsonObject{{"bride", d.couple.bride}, {"groom", d.couple.groom},
                                   {"date", d.couple.date}, {"venue", d.couple.venue},
                                   {"studio", d.couple.studio}, {"set", d.couple.brandSet}}},
            {"logo", QJsonObject{{"enabled", d.logo.enabled}, {"path", pathToJson(d.logo.path, ctx)},
                                 {"pos", pointToJson(d.logo.posNorm)}, {"width", d.logo.widthMm},
                                 {"opacity", d.logo.opacity}}},
            {"pages", pages}};
}

std::optional<Document> fromJsonCtx(const QJsonObject& o, const PathCtx& ctx, QString* error) {
    if (o["format"].toString() != "nidesign") {
        if (error) *error = QStringLiteral("Tệp không phải thiết kế NI Editor.");
        return std::nullopt;
    }
    if (o["version"].toInt() > 1) {
        if (error) *error = QStringLiteral("Tệp được tạo bởi phiên bản NI Editor mới hơn.");
        return std::nullopt;
    }
    Document d;
    auto s = o["settings"].toObject();
    d.settings.kind = kindFromString(s["kind"].toString());
    auto ps = s["pageSize"].toArray();
    d.settings.pageSizeMm = QSizeF(ps.at(0).toDouble(), ps.at(1).toDouble());
    d.settings.spread = s["spread"].toBool();
    d.settings.bleedMm = s["bleed"].toDouble();
    d.settings.safeMarginMm = s["safeMargin"].toDouble(5);
    d.settings.dpi = s["dpi"].toInt(300);
    auto c = o["couple"].toObject();
    d.couple = {c["bride"].toString(), c["groom"].toString(), c["date"].toString(), c["venue"].toString(),
                c["studio"].toString(kDefaultStudio), c["set"].toString(kDefaultSet)};
    for (const auto& v : o["photoPool"].toArray()) d.photoPool << pathFromJson(v, ctx);
    auto l = o["logo"].toObject();
    d.logo.enabled = l["enabled"].toBool();
    d.logo.path = pathFromJson(l["path"], ctx);
    d.logo.posNorm = pointFromJson(l["pos"], QPointF(0.9, 0.92));
    d.logo.widthMm = l["width"].toDouble(30);
    d.logo.opacity = l["opacity"].toDouble(0.8);
    for (const auto& pv : o["pages"].toArray()) {
        auto po = pv.toObject();
        Page p;
        p.id = po["id"].toString();
        auto bg = po["background"].toObject();
        p.background.kind = bgKindFromString(bg["kind"].toString());
        p.background.color = colorFromString(bg["color"].toString("#ffffffff"));
        p.background.imagePath = pathFromJson(bg["image"], ctx);
        p.background.textureId = bg["texture"].toString();
        p.background.blurRadiusMm = bg["blur"].toDouble(8);
        for (const auto& ev : po["elements"].toArray()) p.elements.append(elementFromJson(ev.toObject(), ctx));
        d.pages.append(p);
    }
    if (d.pages.isEmpty()) d.pages.append(Page{newId(), {}, {}});
    return d;
}

void forEachImagePath(Document& d, const std::function<void(QString&)>& fn) {
    if (!d.logo.path.isEmpty()) fn(d.logo.path);
    for (auto& p : d.pages) {
        if (!p.background.imagePath.isEmpty()) fn(p.background.imagePath);
        for (auto& e : p.elements)
            if (auto* im = std::get_if<ImageElement>(&e.data))
                if (!im->path.isEmpty()) fn(im->path);
    }
}

}  // namespace

QByteArray elementKey(const Element& e) {
    return QJsonDocument(elementToJson(e, PathCtx{})).toJson(QJsonDocument::Compact);
}

QByteArray pageKey(const Document& d, int page) {
    if (page < 0 || page >= d.pages.size()) return {};
    Document one = d;
    one.pages = {d.pages[page]};
    one.pages[0].id.clear();
    return QCryptographicHash::hash(QJsonDocument(toJsonCtx(one, PathCtx{})).toJson(QJsonDocument::Compact), QCryptographicHash::Sha1);
}

QString colorToString(const QColor& c) { return c.isValid() ? c.name(QColor::HexArgb) : QString(); }
QColor colorFromString(const QString& s) { return s.isEmpty() ? QColor() : QColor(s); }

QString alignToString(Qt::Alignment a) {
    if (a & Qt::AlignLeft) return "left";
    if (a & Qt::AlignRight) return "right";
    return "center";
}
Qt::Alignment alignFromString(const QString& s) {
    if (s == "left") return Qt::AlignLeft;
    if (s == "right") return Qt::AlignRight;
    return Qt::AlignHCenter;
}

QJsonObject textStyleToJson(const TextStyle& s) {
    return {{"family", s.family}, {"styleName", s.styleName}, {"size", s.sizePt},
            {"color", colorToString(s.color)}, {"letterSpacingPct", s.letterSpacingPct},
            {"lineHeight", s.lineHeight}, {"align", alignToString(s.align)}, {"uppercase", s.uppercase},
            {"shadow", s.shadow}, {"shadowColor", colorToString(s.shadowColor)}, {"shadowBlur", s.shadowBlurMm},
            {"shadowOffset", pointToJson(s.shadowOffsetMm)}, {"outline", s.outline},
            {"outlineColor", colorToString(s.outlineColor)}, {"outlineWidth", s.outlineWidthMm}, {"fitToBox", s.fitToBox}};
}
TextStyle textStyleFromJson(const QJsonObject& o) {
    TextStyle s;
    s.family = o["family"].toString();
    s.styleName = o["styleName"].toString();
    s.sizePt = o["size"].toDouble(24);
    s.color = colorFromString(o["color"].toString("#ff000000"));
    s.letterSpacingPct = o["letterSpacingPct"].toDouble();
    s.lineHeight = o["lineHeight"].toDouble(1.2);
    s.align = alignFromString(o["align"].toString());
    s.uppercase = o["uppercase"].toBool();
    s.shadow = o["shadow"].toBool();
    if (o.contains("shadowColor")) s.shadowColor = colorFromString(o["shadowColor"].toString());
    s.shadowBlurMm = o["shadowBlur"].toDouble(1.0);
    s.shadowOffsetMm = pointFromJson(o["shadowOffset"], QPointF(0.5, 0.5));
    s.outline = o["outline"].toBool();
    if (o.contains("outlineColor")) s.outlineColor = colorFromString(o["outlineColor"].toString());
    s.outlineWidthMm = o["outlineWidth"].toDouble(0.3);
    s.fitToBox = o["fitToBox"].toBool();
    return s;
}

QJsonObject toJson(const Document& d) { return toJsonCtx(d, PathCtx{}); }

std::optional<Document> fromJson(const QJsonObject& o, QString* error) { return fromJsonCtx(o, PathCtx{}, error); }

bool saveDocument(Document& d, const QString& path, QString* error) {
    PathCtx ctx{QFileInfo(path).absoluteDir(), true};
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly)) {
        if (error) *error = QStringLiteral("Không ghi được tệp: %1").arg(f.errorString());
        return false;
    }
    f.write(QJsonDocument(toJsonCtx(d, ctx)).toJson(QJsonDocument::Indented));
    if (!f.commit()) {
        if (error) *error = QStringLiteral("Không ghi được tệp: %1").arg(f.errorString());
        return false;
    }
    d.filePath = QFileInfo(path).absoluteFilePath();
    return true;
}

std::optional<Document> loadDocument(const QString& path, QString* error) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        if (error) *error = QStringLiteral("Không mở được tệp: %1").arg(f.errorString());
        return std::nullopt;
    }
    QJsonParseError pe;
    auto jd = QJsonDocument::fromJson(f.readAll(), &pe);
    if (!jd.isObject()) {
        if (error) *error = QStringLiteral("Tệp hỏng: %1").arg(pe.errorString());
        return std::nullopt;
    }
    PathCtx ctx{QFileInfo(path).absoluteDir(), true};
    auto d = fromJsonCtx(jd.object(), ctx, error);
    if (d) d->filePath = QFileInfo(path).absoluteFilePath();
    return d;
}

QStringList missingImages(const Document& doc) {
    QStringList out;
    forEachImagePath(const_cast<Document&>(doc), [&](QString& p) {
        if (!QFileInfo::exists(p) && !out.contains(p)) out << p;
    });
    return out;
}

int relinkImage(Document& d, const QString& oldPath, const QString& newPath) {
    const QString oldDir = QFileInfo(oldPath).absolutePath();
    const QString newDir = QFileInfo(newPath).absolutePath();
    int fixed = 0;
    QStringList counted;
    forEachImagePath(d, [&](QString& p) {
        if (p == oldPath) {
            p = newPath;
            if (!counted.contains(oldPath)) { counted << oldPath; ++fixed; }
            return;
        }
        if (QFileInfo::exists(p)) return;
        QFileInfo fi(p);
        if (fi.absolutePath() != oldDir) return;
        const QString cand = QDir(newDir).filePath(fi.fileName());
        if (QFileInfo::exists(cand)) {
            if (!counted.contains(p)) { counted << p; ++fixed; }
            p = cand;
        }
    });
    return fixed;
}

}  // namespace ni
