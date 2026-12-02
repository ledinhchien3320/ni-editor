#include "font_library.h"
#include "renderer.h"
#include <QFileInfo>
#include <QSvgRenderer>
#include <QTextBoundaryFinder>
#include <QTextLayout>
#include <QtMath>
#include <algorithm>
#include "crop.h"
#include "text_vars.h"

namespace ni {

namespace {

double coverBase(QSize img, QSizeF frame) {
    return std::max(frame.width() / img.width(), frame.height() / img.height());
}

QImage loadForRender(ImageProvider& prov, const QString& path, const RenderOptions& o) {
    QImage img = o.preview ? prov.proxy(path, o.proxyMaxEdge) : prov.full(path, o.target, o.sixteenBit);
    if (img.isNull() && o.failedImages && !path.isEmpty() && !o.failedImages->contains(path)) o.failedImages->append(path);
    return img;
}

void paintImageElement(QPainter& p, const Element& e, const ImageElement& ie, ImageProvider& prov,
                       const RenderOptions& o, double pxPerMm) {
    const QSizeF frame = e.rectMm.size();
    const QRectF local(QPointF(0, 0), frame);
    QPainterPath clip;
    if (ie.cornerRadiusMm > 0) clip.addRoundedRect(local, ie.cornerRadiusMm, ie.cornerRadiusMm);
    else clip.addRect(local);
    if (!ie.path.isEmpty()) {
        QImage img = loadForRender(prov, ie.path, o);
        if (!img.isNull()) {
            p.save();
            p.setClipPath(clip, Qt::IntersectClip);
            QTransform t = imageToFrame(ie.crop, img.size(), frame);
            // Pre-downscale with area averaging when the image is much larger than its printed size.
            const double sf = pxPerMm * coverBase(img.size(), frame) * ie.crop.scale;
            if (sf < 0.75) {
                QRect bbox = visibleSourcePolygon(ie.crop, img.size(), frame).boundingRect().toAlignedRect()
                                 .adjusted(-4, -4, 4, 4).intersected(img.rect());
                QSize target(std::max(1, qRound(bbox.width() * sf)), std::max(1, qRound(bbox.height() * sf)));
                QImage part = img.copy(bbox).scaled(target, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
                img = QImage();
                const double sx = double(bbox.width()) / target.width(), sy = double(bbox.height()) / target.height();
                t = QTransform::fromScale(sx, sy) * QTransform::fromTranslate(bbox.x(), bbox.y()) * t;
                img = part;
            }
            p.setTransform(t, true);
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            p.drawImage(QPointF(0, 0), img);
            p.restore();
        }
    }
    if (ie.borderMm > 0) {
        p.save();
        QPen pen(convertColor(ie.borderColor, o.target), ie.borderMm);
        pen.setJoinStyle(Qt::MiterJoin);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        const double h = ie.borderMm / 2;
        if (ie.cornerRadiusMm > 0) p.drawRoundedRect(local.adjusted(h, h, -h, -h), ie.cornerRadiusMm, ie.cornerRadiusMm);
        else p.drawRect(local.adjusted(h, h, -h, -h));
        p.restore();
    }
}

void paintBackground(QPainter& p, const Document& d, const Page& page, ImageProvider& prov, const RenderOptions& o,
                     double pxPerMm) {
    const QSizeF canvas = d.canvasSizeMm();
    const double b = d.settings.bleedMm;
    const QRectF full(-b, -b, canvas.width() + 2 * b, canvas.height() + 2 * b);
    p.fillRect(full, convertColor(page.background.kind == Background::Color ? page.background.color : QColor(Qt::white), o.target));
    if (page.background.kind == Background::Texture && !page.background.textureId.isEmpty()) {
        const QString path = o.assetsDir + "/textures/" + page.background.textureId + ".jpg";
        QImage tex = o.preview ? prov.proxy(path, 1024) : prov.full(path, o.target, false);
        if (!tex.isNull()) {
            const double tileMm = 200.0;
            QImage scaled = tex.scaled(QSize(std::max(1, qRound(tileMm * pxPerMm)), std::max(1, qRound(tileMm * pxPerMm))),
                                       Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
            p.save();
            p.scale(1.0 / pxPerMm, 1.0 / pxPerMm);
            p.drawTiledPixmap(QRectF(full.x() * pxPerMm, full.y() * pxPerMm, full.width() * pxPerMm, full.height() * pxPerMm),
                              QPixmap::fromImage(scaled));
            p.restore();
        }
    } else if (page.background.kind == Background::BlurredImage && !page.background.imagePath.isEmpty()) {
        QImage src = prov.proxy(page.background.imagePath, 512);
        if (!src.isNull()) {
            const int r = std::max(1, qRound(page.background.blurRadiusMm * 512.0 / std::max(full.width(), full.height())));
            QImage bl = boxBlur(src.convertToFormat(QImage::Format_ARGB32_Premultiplied), r);
            if (o.target.isValid() && o.target != QColorSpace(QColorSpace::SRgb)) {
                bl.setColorSpace(QColorSpace::SRgb);
                bl.convertToColorSpace(o.target);
            }
            const double s = std::max(full.width() / bl.width(), full.height() / bl.height());
            const QSizeF drawn(bl.width() * s, bl.height() * s);
            p.save();
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            p.drawImage(QRectF(full.center() - QPointF(drawn.width() / 2, drawn.height() / 2), drawn), bl);
            p.restore();
        }
    }
}

}  // namespace

QColor convertColor(const QColor& srgb, const QColorSpace& target) {
    if (!target.isValid() || target == QColorSpace(QColorSpace::SRgb)) return srgb;
    QColor c = QColorSpace(QColorSpace::SRgb).transformationToColorSpace(target).map(srgb);
    c.setAlpha(srgb.alpha());
    return c;
}

QImage boxBlur(const QImage& srcIn, int r) {
    if (r <= 0) return srcIn;
    QImage img = srcIn.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    const int w = img.width(), h = img.height();
    QVector<int> acc(4);
    auto pass = [&](bool horizontal) {
        QImage out(img.size(), img.format());
        const int n = horizontal ? w : h, lines = horizontal ? h : w;
        for (int l = 0; l < lines; ++l) {
            auto px = [&](int i) -> QRgb {
                i = std::clamp(i, 0, n - 1);
                return horizontal ? reinterpret_cast<const QRgb*>(img.constScanLine(l))[i]
                                  : reinterpret_cast<const QRgb*>(img.constScanLine(i))[l];
            };
            long s[4] = {0, 0, 0, 0};
            for (int i = -r; i <= r; ++i) {
                QRgb c = px(i);
                s[0] += qRed(c); s[1] += qGreen(c); s[2] += qBlue(c); s[3] += qAlpha(c);
            }
            const int win = 2 * r + 1;
            for (int i = 0; i < n; ++i) {
                QRgb v = qRgba(int(s[0] / win), int(s[1] / win), int(s[2] / win), int(s[3] / win));
                if (horizontal) reinterpret_cast<QRgb*>(out.scanLine(l))[i] = v;
                else reinterpret_cast<QRgb*>(out.scanLine(i))[l] = v;
                QRgb add = px(i + r + 1), sub = px(i - r);
                s[0] += qRed(add) - qRed(sub); s[1] += qGreen(add) - qGreen(sub);
                s[2] += qBlue(add) - qBlue(sub); s[3] += qAlpha(add) - qAlpha(sub);
            }
        }
        img = out;
    };
    for (int k = 0; k < 3; ++k) { pass(true); pass(false); }
    img.setColorSpace(srcIn.colorSpace());
    return img;
}

QImage renderDecoration(const QString& assetsDir, const QString& svgId, QSize px, const QColor& tint) {
    QImage img(px, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QSvgRenderer r(assetsDir + "/decorations/" + svgId + ".svg");
    if (!r.isValid() || px.isEmpty()) return img;
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    r.render(&p, QRectF(QPointF(0, 0), QSizeF(px)));
    if (tint.isValid()) {
        p.setCompositionMode(QPainter::CompositionMode_SourceIn);
        p.fillRect(img.rect(), tint);
    }
    return img;
}

namespace {
QStringList graphemes(const QString& s) {
    QStringList out;
    QTextBoundaryFinder f(QTextBoundaryFinder::Grapheme, s);
    int prev = 0;
    while (f.toNextBoundary() != -1) {
        out << s.mid(prev, f.position() - prev);
        prev = f.position();
    }
    return out;
}
}  // namespace

namespace {
QPainterPath layoutText(const TextElement& t, const QString& text, const QRectF& box, int pixelSize, bool wrap = true) {
    QFont font(resolvedFamily(t.style.family));
    if (!t.style.styleName.isEmpty()) font.setStyleName(t.style.styleName);
    font.setPixelSize(std::max(1, pixelSize));
    font.setHintingPreference(QFont::PreferNoHinting);
    // Letter spacing is applied between whole letters (grapheme clusters) so Vietnamese tone marks stay on
    // their letter; Qt's own letter spacing would also shift mark glyphs.
    const double spacing = t.style.letterSpacingPct / 100.0 * font.pixelSize();
    QFont layoutFont = font;
    if (spacing != 0) layoutFont.setLetterSpacing(QFont::AbsoluteSpacing, spacing);
    QFontMetricsF fm(font);
    const double lineH = font.pixelSize() * t.style.lineHeight;

    struct Line { QStringList clusters; double w; QString s; };
    auto measure = [&](const QString& s) {
        Line l;
        l.s = s;
        if (spacing == 0) { l.w = fm.horizontalAdvance(s); return l; }
        l.clusters = graphemes(s);
        l.w = 0;
        for (const auto& c : l.clusters) l.w += fm.horizontalAdvance(c);
        l.w += spacing * std::max(0, int(l.clusters.size()) - 1);
        return l;
    };
    QVector<Line> lines;
    for (const QString& para : text.split('\n')) {
        QTextLayout layout(para, layoutFont);
        QTextOption opt;
        opt.setWrapMode(wrap ? QTextOption::WordWrap : QTextOption::NoWrap);
        layout.setTextOption(opt);
        layout.beginLayout();
        bool any = false;
        while (true) {
            QTextLine l = layout.createLine();
            if (!l.isValid()) break;
            l.setLineWidth(wrap ? box.width() : 1e9);
            lines.append(measure(para.mid(l.textStart(), l.textLength()).trimmed()));
            any = true;
        }
        layout.endLayout();
        if (!any) lines.append(measure(QString()));
    }
    const double blockH = lines.size() * lineH;
    double y = box.top() + (box.height() - blockH) / 2 + (lineH - (fm.ascent() + fm.descent())) / 2 + fm.ascent();
    QPainterPath path;
    for (const auto& l : lines) {
        double x = box.left();
        if (t.style.align & Qt::AlignHCenter) x += (box.width() - l.w) / 2;
        else if (t.style.align & Qt::AlignRight) x += box.width() - l.w;
        if (spacing == 0) {
            path.addText(QPointF(x, y), font, l.s);
        } else {
            for (const auto& c : l.clusters) {
                path.addText(QPointF(x, y), font, c);
                x += fm.horizontalAdvance(c) + spacing;
            }
        }
        y += lineH;
    }
    return path;
}
}  // namespace

QPainterPath textPath(const TextElement& t, const QRectF& boxIn, double pxPerMm, const CoupleInfo& couple) {
    // Layout (line breaks, fit-to-box) always happens at a fixed reference resolution and the vector result is
    // scaled, so screen and print wrap identically.
    constexpr double kRef = 10.0;
    const double k = pxPerMm / kRef;
    const QRectF box(0, 0, boxIn.width() / k, boxIn.height() / k);
    QTransform out = QTransform::fromScale(k, k) * QTransform::fromTranslate(boxIn.left(), boxIn.top());
    QString text = resolveVars(t.text, couple);
    if (t.style.uppercase) text = text.toUpper();
    const int base = std::max(1, qRound(ptToMm(t.style.sizePt) * kRef));
    int size = base;
    QPainterPath path = layoutText(t, text, box, size);
    if (!t.style.fitToBox) return out.map(path);
    auto fits = [&](const QPainterPath& pth) {
        const QRectF r = pth.boundingRect();
        return r.height() <= box.height() && r.width() <= box.width();
    };
    // Prefer keeping each line unbroken (names, short phrases) if that needs at most a moderate shrink.
    for (int s = base; s >= base * 0.72 && s > 2; s = int(s * 0.95)) {
        QPainterPath one = layoutText(t, text, box, s, false);
        if (fits(one)) return out.map(one);
    }
    for (int i = 0; i < 40 && size > 2; ++i) {
        const QRectF r = path.boundingRect();
        if (r.height() <= box.height() && r.width() <= box.width()) break;
        size = std::max(2, int(size * 0.93));
        path = layoutText(t, text, box, size);
    }
    return out.map(path);
}

void drawText(QPainter& p, const TextElement& t, const QRectF& box, double pxPerMm, const CoupleInfo& couple) {
    const QPainterPath path = textPath(t, box, pxPerMm, couple);
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    if (t.style.shadow) {
        const int blur = std::max(0, qRound(t.style.shadowBlurMm * pxPerMm / 2));
        const QRectF br = path.boundingRect().adjusted(-3 * blur - 2, -3 * blur - 2, 3 * blur + 2, 3 * blur + 2);
        QImage sh(br.size().toSize() + QSize(1, 1), QImage::Format_ARGB32_Premultiplied);
        sh.fill(Qt::transparent);
        {
            QPainter sp(&sh);
            sp.setRenderHint(QPainter::Antialiasing);
            sp.translate(-br.topLeft());
            sp.fillPath(path, t.style.shadowColor);
        }
        sh = boxBlur(sh, blur);
        p.drawImage(br.topLeft() + t.style.shadowOffsetMm * pxPerMm, sh);
    }
    if (t.style.outline && t.style.outlineWidthMm > 0) {
        QPen pen(t.style.outlineColor, 2 * t.style.outlineWidthMm * pxPerMm);
        pen.setJoinStyle(Qt::RoundJoin);
        p.strokePath(path, pen);
    }
    p.fillPath(path, t.style.color);
    p.restore();
}

QSize renderSizePx(const Document& d, const RenderOptions& o) {
    const QSizeF c = d.canvasSizeMm();
    const double b = o.includeBleed ? d.settings.bleedMm : 0;
    return QSize(qRound(mmToPx(c.width() + 2 * b, o.dpi)), qRound(mmToPx(c.height() + 2 * b, o.dpi)));
}

void paintPage(QPainter& p, const Document& d, int pageIndex, ImageProvider& prov, const RenderOptions& o, double pxPerMm) {
    if (pageIndex < 0 || pageIndex >= d.pages.size()) return;
    const Page& page = d.pages[pageIndex];
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    paintBackground(p, d, page, prov, o, pxPerMm);
    for (const Element& e : page.elements) {
        if (e.hidden) continue;
        p.save();
        p.setOpacity(e.opacity);
        p.translate(e.rectMm.center());
        p.rotate(e.rotationDeg);
        p.translate(-e.rectMm.width() / 2, -e.rectMm.height() / 2);
        if (auto* ie = std::get_if<ImageElement>(&e.data)) {
            paintImageElement(p, e, *ie, prov, o, pxPerMm);
        } else if (auto* te = std::get_if<TextElement>(&e.data)) {
            TextElement conv = *te;
            conv.style.color = convertColor(te->style.color, o.target);
            conv.style.shadowColor = convertColor(te->style.shadowColor, o.target);
            conv.style.outlineColor = convertColor(te->style.outlineColor, o.target);
            p.scale(1.0 / pxPerMm, 1.0 / pxPerMm);
            drawText(p, conv, QRectF(QPointF(0, 0), e.rectMm.size() * pxPerMm), pxPerMm, d.couple);
        } else if (auto* de = std::get_if<DecorationElement>(&e.data)) {
            const QSize px(std::max(1, qRound(e.rectMm.width() * pxPerMm)), std::max(1, qRound(e.rectMm.height() * pxPerMm)));
            const QColor tint = de->tint.isValid() ? convertColor(de->tint, o.target) : QColor();
            p.drawImage(QRectF(QPointF(0, 0), e.rectMm.size()), renderDecoration(o.assetsDir, de->svgId, px, tint));
        }
        p.restore();
    }
    if (o.drawLogo && d.logo.enabled && QFileInfo::exists(d.logo.path)) {
        const QSizeF c = d.canvasSizeMm();
        QImage logo;
        if (d.logo.path.endsWith(".svg", Qt::CaseInsensitive)) {
            QSvgRenderer r(d.logo.path);
            const QSizeF ds = r.defaultSize();
            const QSize px(qRound(d.logo.widthMm * pxPerMm), qRound(d.logo.widthMm * pxPerMm * ds.height() / std::max(1.0, ds.width())));
            logo = QImage(px, QImage::Format_ARGB32_Premultiplied);
            logo.fill(Qt::transparent);
            QPainter lp(&logo);
            r.render(&lp);
        } else {
            logo = loadForRender(prov, d.logo.path, o);
        }
        if (!logo.isNull()) {
            const double h = d.logo.widthMm * logo.height() / std::max(1, logo.width());
            const QPointF center(d.logo.posNorm.x() * c.width(), d.logo.posNorm.y() * c.height());
            p.save();
            p.setOpacity(d.logo.opacity);
            p.drawImage(QRectF(center - QPointF(d.logo.widthMm / 2, h / 2), QSizeF(d.logo.widthMm, h)), logo);
            p.restore();
        }
    }
}

QImage renderPage(const Document& d, int pageIndex, ImageProvider& prov, const RenderOptions& o) {
    const QSize size = renderSizePx(d, o);
    QImage img(size, o.sixteenBit ? QImage::Format_RGBX64 : QImage::Format_RGB32);
    img.setColorSpace(o.target.isValid() ? o.target : QColorSpace(QColorSpace::SRgb));
    img.fill(Qt::white);
    const double pxPerMm = o.dpi / 25.4;
    const double b = o.includeBleed ? d.settings.bleedMm : 0;
    QPainter p(&img);
    p.scale(pxPerMm, pxPerMm);
    p.translate(b, b);
    paintPage(p, d, pageIndex, prov, o, pxPerMm);
    p.end();
    const int dpm = qRound(o.dpi / 0.0254);
    img.setDotsPerMeterX(dpm);
    img.setDotsPerMeterY(dpm);
    return img;
}

}  // namespace ni
