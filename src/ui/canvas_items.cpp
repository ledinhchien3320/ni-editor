#include "canvas_items.h"
#include <QFileInfo>
#include <QPainter>
#include <QPainterPath>
#include "display_profile.h"
#include "renderer.h"
#include "text_vars.h"

namespace ni {

namespace {
constexpr double kTextPxPerMm = 10.0;  // text is laid out at 10 px/mm and scaled by the view

QImage toDisplay(const QImage& srgb) {
    static const QColorSpace display = displayColorSpace();
    if (srgb.isNull() || !display.isValid() || display == QColorSpace(QColorSpace::SRgb)) return srgb;
    QImage c = srgb;
    c.setColorSpace(QColorSpace::SRgb);
    c.convertToColorSpace(display);
    return c;
}
}  // namespace

ElementItem::ElementItem(const Element& e) : m_el(e) {
    setPos(e.rectMm.center());
    setRotation(e.rotationDeg);
    setOpacity(e.opacity);
    setVisible(!e.hidden);
}

QRectF ElementItem::boundingRect() const {
    return localRect().adjusted(-2, -2, 2, 2);
}

FrameItem::FrameItem(const Element& e, ImageProvider* prov) : ElementItem(e) {
    const auto& ie = std::get<ImageElement>(e.data);
    if (ie.path.isEmpty() || !prov) return;
    if (!QFileInfo::exists(ie.path)) {
        m_missing = true;
        return;
    }
    m_proxy = toDisplay(prov->proxy(ie.path));
    const ImageInfo inf = prov->info(ie.path);
    if (inf.exists) m_level = ni::resolutionLevel(effectiveDpi(ie.crop, inf.sizePx, e.rectMm.size()));
}

void FrameItem::paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*) {
    const auto& ie = std::get<ImageElement>(m_el.data);
    const QRectF r = localRect();
    p->setRenderHint(QPainter::Antialiasing);
    p->setRenderHint(QPainter::SmoothPixmapTransform);
    QPainterPath clip;
    if (ie.cornerRadiusMm > 0) clip.addRoundedRect(r, ie.cornerRadiusMm, ie.cornerRadiusMm);
    else clip.addRect(r);
    if (!m_proxy.isNull()) {
        const QTransform t = imageToFrame(ie.crop, m_proxy.size(), r.size()) * QTransform::fromTranslate(r.left(), r.top());
        if (m_showFull) {
            p->save();
            p->setOpacity(0.35);
            p->setTransform(t, true);
            p->drawImage(QPointF(0, 0), m_proxy);
            p->restore();
        }
        p->save();
        p->setClipPath(clip);
        p->setTransform(t, true);
        p->drawImage(QPointF(0, 0), m_proxy);
        p->restore();
    } else {
        p->fillPath(clip, m_missing ? QColor(250, 226, 226) : QColor(236, 233, 229));
        p->setPen(QPen(QColor(150, 140, 130), 0, Qt::DashLine));
        p->drawPath(clip);
        QFont f;
        f.setPixelSize(std::max(2, int(std::min(r.width(), r.height()) / 9)));
        p->setFont(f);
        p->setPen(m_missing ? QColor(170, 60, 60) : QColor(120, 110, 100));
        p->drawText(r, Qt::AlignCenter | Qt::TextWordWrap, m_missing ? QStringLiteral("Thiếu ảnh") : QStringLiteral("Kéo ảnh vào đây"));
    }
    if (ie.borderMm > 0) {
        p->setPen(QPen(ie.borderColor, ie.borderMm, Qt::SolidLine, Qt::FlatCap, Qt::MiterJoin));
        p->setBrush(Qt::NoBrush);
        const double h = ie.borderMm / 2;
        if (ie.cornerRadiusMm > 0) p->drawRoundedRect(r.adjusted(h, h, -h, -h), ie.cornerRadiusMm, ie.cornerRadiusMm);
        else p->drawRect(r.adjusted(h, h, -h, -h));
    }
    if (!m_proxy.isNull() && m_level != ResolutionLevel::Ok) {
        const double s = std::clamp(std::min(r.width(), r.height()) * 0.1, 3.0, 9.0);
        const QRectF badge(r.right() - s * 1.4, r.top() + s * 0.4, s, s);
        p->setPen(Qt::NoPen);
        p->setBrush(m_level == ResolutionLevel::Bad ? QColor(205, 50, 50) : QColor(230, 170, 30));
        p->drawEllipse(badge);
        QFont f;
        f.setPixelSize(std::max(1, int(s * 0.75)));
        f.setBold(true);
        p->setFont(f);
        p->setPen(Qt::white);
        p->drawText(badge, Qt::AlignCenter, "!");
    }
}

TextItem::TextItem(const Element& e, const CoupleInfo& couple) : ElementItem(e), m_couple(couple) {}

QString TextItem::displayText() const {
    return resolveVars(std::get<TextElement>(m_el.data).text, m_couple);
}

void TextItem::paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*) {
    const QRectF r = localRect();
    p->save();
    p->translate(r.topLeft());
    p->scale(1.0 / kTextPxPerMm, 1.0 / kTextPxPerMm);
    drawText(*p, std::get<TextElement>(m_el.data), QRectF(QPointF(0, 0), r.size() * kTextPxPerMm), kTextPxPerMm, m_couple);
    p->restore();
}

DecorationItem::DecorationItem(const Element& e, const QString& assetsDir) : ElementItem(e) {
    const auto& d = std::get<DecorationElement>(e.data);
    const QSize px(std::max(1, qRound(e.rectMm.width() * 8)), std::max(1, qRound(e.rectMm.height() * 8)));
    m_image = renderDecoration(assetsDir, d.svgId, px, d.tint);
}

void DecorationItem::paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*) {
    p->setRenderHint(QPainter::SmoothPixmapTransform);
    p->drawImage(localRect(), m_image);
}

}  // namespace ni
