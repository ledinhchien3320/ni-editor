#include <QDir>
#include <QFileInfo>
#include <QLinearGradient>
#include <QPainter>
#include <QRadialGradient>
#include "renderer.h"
#include "template.h"

namespace ni {

namespace {
QString placeholder(const QString& dir, bool portrait, int n) {
    QDir().mkpath(dir);
    const QString path = QDir(dir).filePath(QStringLiteral("ph-%1-%2.jpg").arg(portrait ? "p" : "l").arg(n));
    if (QFileInfo::exists(path)) return path;
    static const QColor tones[][2] = {{QColor(214, 204, 192), QColor(160, 146, 132)}, {QColor(200, 206, 204), QColor(132, 146, 144)},
                                      {QColor(222, 210, 206), QColor(170, 148, 146)}, {QColor(206, 202, 188), QColor(150, 146, 120)}};
    const auto& t = tones[n % 4];
    QImage img(portrait ? QSize(800, 1200) : QSize(1200, 800), QImage::Format_RGB32);
    QPainter p(&img);
    QLinearGradient g(0, 0, img.width() * 0.3, img.height());
    g.setColorAt(0, t[0]);
    g.setColorAt(1, t[1]);
    p.fillRect(img.rect(), g);
    // soft "subject" shape so frames read like photos
    p.setRenderHint(QPainter::Antialiasing);
    QRadialGradient sub(img.width() * 0.5, img.height() * 0.62, img.height() * 0.42);
    sub.setColorAt(0, QColor(255, 255, 255, 70));
    sub.setColorAt(1, QColor(255, 255, 255, 0));
    p.fillRect(img.rect(), sub);
    p.setBrush(QColor(90, 80, 74, 60));
    p.setPen(Qt::NoPen);
    const double s = std::min(img.width(), img.height());
    p.drawEllipse(QPointF(img.width() * 0.44, img.height() * 0.42), s * 0.07, s * 0.07);
    p.drawEllipse(QPointF(img.width() * 0.57, img.height() * 0.44), s * 0.065, s * 0.065);
    p.drawRoundedRect(QRectF(img.width() * 0.36, img.height() * 0.5, s * 0.16, img.height() * 0.5), s * 0.06, s * 0.06);
    p.drawRoundedRect(QRectF(img.width() * 0.5, img.height() * 0.52, s * 0.15, img.height() * 0.48), s * 0.06, s * 0.06);
    p.end();
    img.save(path, "jpg", 85);
    return path;
}
}  // namespace

QImage renderTemplateThumb(const Template& t, QSize size, ImageProvider& prov, const QString& placeholderDir) {
    Document d;
    d.couple = {QStringLiteral("Ngọc Ánh"), QStringLiteral("Đức Huy"), QStringLiteral("12.12.2026"), QStringLiteral("Glow House")};
    Page page;
    page.id = newId();
    const double H = 100.0;
    if (t.kind == "text") {
        const double boxW = 90.0, boxH = boxW / t.aspect;
        const double pageW = 100.0, pageH = std::max(40.0, boxH + 20);
        d.settings.kind = DocKind::PhotoDecor;
        d.settings.pageSizeMm = QSizeF(pageW, pageH);
        // Most text decor is white for photos: preview light type on a warm photo-like tone, dark type on paper.
        int light = 0;
        for (const auto& x : t.texts) light += x.style.color.lightness() > 200 ? 1 : -1;
        page.background.color = light > 0 ? QColor(0x8E, 0x84, 0x7B) : QColor(0xF3, 0xF0, 0xEB);
        page.elements = placeTextDecor(t, QRectF((pageW - boxW) / 2, (pageH - boxH) / 2, boxW, boxH), pageH);
        d.pages.append(page);
    } else {
        d.settings.kind = t.kind == "album" ? DocKind::Album : t.kind == "social" ? DocKind::Social : DocKind::Collage;
        d.settings.spread = t.spread;
        d.settings.pageSizeMm = QSizeF(t.spread ? t.aspect * H / 2 : t.aspect * H, H);
        QStringList imgs;
        int n = 0;
        for (const auto& f : t.frames) {
            const double fa = f.rect.width() * t.aspect / f.rect.height();
            imgs << placeholder(placeholderDir, fa < 1.0, n++);
        }
        applyTemplate(page, d.settings, t, imgs, prov, nullptr);
        d.pages.append(page);
    }
    const QSizeF c = d.canvasSizeMm();
    RenderOptions o;
    o.preview = true;
    o.includeBleed = false;
    o.drawLogo = false;
    o.dpi = std::max(10, int(std::min(size.width() / (c.width() / 25.4), size.height() / (c.height() / 25.4))));
    return renderPage(d, 0, prov, o);
}

}  // namespace ni
