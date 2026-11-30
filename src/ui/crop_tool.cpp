#include "crop_tool.h"
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QSlider>
#include <QVBoxLayout>
#include <cmath>
#include "crop.h"

namespace ni {

class CropCanvas : public QWidget {
public:
    explicit CropCanvas(CropToolDialog* d) : QWidget(d), m_d(d) {
        setMinimumSize(640, 460);
        setMouseTracking(true);
    }

protected:
    QTransform imgToWidget() const {
        const QSizeF s = m_d->m_img.size();
        const double k = std::min((width() - 40) / s.width(), (height() - 40) / s.height());
        return QTransform::fromScale(k, k) * QTransform::fromTranslate((width() - s.width() * k) / 2, (height() - s.height() * k) / 2);
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.fillRect(rect(), QColor(40, 40, 42));
        const QTransform t = imgToWidget();
        const QRectF r = t.mapRect(m_d->m_rect);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.setRenderHint(QPainter::Antialiasing);
        p.save();
        p.translate(r.center());
        p.setTransform(m_d->previewRotation(), true);
        p.scale(m_d->m_flipH ? -1 : 1, m_d->m_flipV ? -1 : 1);
        p.translate(-r.center());
        p.setTransform(t, true);
        p.drawImage(QPointF(0, 0), m_d->m_img);
        p.restore();
        QPainterPath dim;
        dim.addRect(rect());
        QPainterPath hole;
        hole.addRect(r);
        p.fillPath(dim.subtracted(hole), QColor(0, 0, 0, 140));
        p.setPen(QPen(Qt::white, 1.5));
        p.drawRect(r);
        p.setPen(QPen(QColor(255, 255, 255, 140), 1));
        for (int i = 1; i < 3; ++i) {
            p.drawLine(QPointF(r.left() + r.width() * i / 3, r.top()), QPointF(r.left() + r.width() * i / 3, r.bottom()));
            p.drawLine(QPointF(r.left(), r.top() + r.height() * i / 3), QPointF(r.right(), r.top() + r.height() * i / 3));
        }
        p.setBrush(Qt::white);
        for (const QPointF c : {r.topLeft(), r.topRight(), r.bottomLeft(), r.bottomRight()}) p.drawRect(QRectF(c - QPointF(5, 5), QSizeF(10, 10)));
    }
    int cornerAt(QPointF w) const {
        const QRectF r = imgToWidget().mapRect(m_d->m_rect);
        const QPointF cs[4] = {r.topLeft(), r.topRight(), r.bottomRight(), r.bottomLeft()};
        for (int i = 0; i < 4; ++i)
            if (QLineF(cs[i], w).length() < 12) return i;
        return -1;
    }
    void mousePressEvent(QMouseEvent* e) override {
        m_corner = cornerAt(e->position());
        m_press = imgToWidget().inverted().map(e->position());
        m_orig = m_d->m_rect;
        m_drag = m_corner >= 0 || m_orig.contains(m_press);
    }
    void mouseMoveEvent(QMouseEvent* e) override {
        if (!m_drag) {
            setCursor(cornerAt(e->position()) >= 0 ? Qt::SizeFDiagCursor : Qt::ArrowCursor);
            return;
        }
        const QPointF p = imgToWidget().inverted().map(e->position());
        const QRectF bounds(QPointF(0, 0), QSizeF(m_d->m_img.size()));
        QRectF r = m_orig;
        if (m_corner < 0) {
            r.translate(p - m_press);
            r.moveLeft(std::clamp(r.left(), 0.0, bounds.width() - r.width()));
            r.moveTop(std::clamp(r.top(), 0.0, bounds.height() - r.height()));
        } else {
            const QPointF anchor = m_corner == 0 ? m_orig.bottomRight() : m_corner == 1 ? m_orig.bottomLeft()
                                 : m_corner == 2 ? m_orig.topLeft() : m_orig.topRight();
            QPointF q(std::clamp(p.x(), 0.0, bounds.width()), std::clamp(p.y(), 0.0, bounds.height()));
            r = QRectF(anchor, q).normalized();
            const double a = m_d->targetAspect();
            if (a > 0) {
                double w = r.width(), h = r.height();
                if (w / h > a) w = h * a; else h = w / a;
                r = QRectF(QPointF(q.x() < anchor.x() ? anchor.x() - w : anchor.x(), q.y() < anchor.y() ? anchor.y() - h : anchor.y()), QSizeF(w, h));
            }
            if (r.width() < 20 || r.height() < 20) return;
        }
        m_d->m_rect = r;
        update();
    }
    void mouseReleaseEvent(QMouseEvent*) override { m_drag = false; }

private:
    CropToolDialog* m_d;
    int m_corner = -1;
    bool m_drag = false;
    QPointF m_press;
    QRectF m_orig;
};

CropToolDialog::CropToolDialog(const ImageElement& el, QSizeF frameMm, ImageProvider* prov, QWidget* parent)
    : QDialog(parent), m_el(el), m_frameMm(frameMm) {
    setWindowTitle(QStringLiteral("Cắt ảnh"));
    m_img = prov ? prov->proxy(el.path, 1600) : QImage();
    if (m_img.isNull()) {
        m_img = QImage(400, 300, QImage::Format_RGB32);
        m_img.fill(Qt::gray);
    }
    m_flipH = el.crop.flipH;
    m_flipV = el.crop.flipV;
    m_angle = el.crop.rotationDeg;

    auto* lay = new QVBoxLayout(this);
    m_canvas = new CropCanvas(this);
    lay->addWidget(m_canvas, 1);
    auto* row = new QHBoxLayout;
    row->addWidget(new QLabel(QStringLiteral("Tỉ lệ:")));
    m_ratioBox = new QComboBox;
    m_ratioBox->addItems({QStringLiteral("Tự do"), "1:1", "4:5", "2:3", "3:4", "16:9", "9:16", QStringLiteral("Theo khung"), QStringLiteral("Tùy chỉnh")});
    row->addWidget(m_ratioBox);
    m_cw = new QDoubleSpinBox;
    m_ch = new QDoubleSpinBox;
    for (auto* sb : {m_cw, m_ch}) { sb->setRange(0.1, 100); sb->setDecimals(1); }
    m_cw->setValue(m_customW);
    m_ch->setValue(m_customH);
    row->addWidget(m_cw);
    row->addWidget(new QLabel(":"));
    row->addWidget(m_ch);
    m_flipHBtn = new QPushButton(QStringLiteral("Lật ngang"));
    m_flipVBtn = new QPushButton(QStringLiteral("Lật dọc"));
    m_flipHBtn->setCheckable(true);
    m_flipVBtn->setCheckable(true);
    row->addWidget(m_flipHBtn);
    row->addWidget(m_flipVBtn);
    row->addWidget(new QLabel(QStringLiteral("Cân thẳng:")));
    m_straighten = new QSlider(Qt::Horizontal);
    m_straighten->setRange(-90, 90);  // half degrees
    m_straighten->setMinimumWidth(160);
    row->addWidget(m_straighten);
    auto* resetBtn = new QPushButton(QStringLiteral("Đặt lại"));
    row->addWidget(resetBtn);
    lay->addLayout(row);
    auto* bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    bb->button(QDialogButtonBox::Ok)->setText(QStringLiteral("Áp dụng"));
    bb->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("Hủy"));
    lay->addWidget(bb);
    connect(bb, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_ratioBox, qOverload<int>(&QComboBox::activated), this, [this](int i) { setRatioPreset(Ratio(i)); });
    connect(m_cw, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this] { setCustomRatio(m_cw->value(), m_ch->value()); });
    connect(m_ch, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this] { setCustomRatio(m_cw->value(), m_ch->value()); });
    connect(m_flipHBtn, &QPushButton::toggled, this, [this](bool on) { setFlip(on, m_flipV); });
    connect(m_flipVBtn, &QPushButton::toggled, this, [this](bool on) { setFlip(m_flipH, on); });
    connect(m_straighten, &QSlider::valueChanged, this, [this](int v) { setStraighten(v / 2.0); });
    connect(resetBtn, &QPushButton::clicked, this, &CropToolDialog::reset);

    // Initial rect: what the frame shows now.
    const double k = std::max(frameMm.width() / m_img.width(), frameMm.height() / m_img.height()) * el.crop.scale;
    QPointF c(el.crop.center.x() * m_img.width(), el.crop.center.y() * m_img.height());
    if (m_flipH) c.setX(m_img.width() - c.x());
    if (m_flipV) c.setY(m_img.height() - c.y());
    const QSizeF sz(frameMm.width() / k, frameMm.height() / k);
    m_rect = QRectF(c - QPointF(sz.width() / 2, sz.height() / 2), sz);
    syncUi();
}

double CropToolDialog::targetAspect() const {
    switch (m_ratio) {
        case Ratio1x1: return 1.0;
        case Ratio4x5: return 0.8;
        case Ratio2x3: return 2.0 / 3.0;
        case Ratio3x4: return 0.75;
        case Ratio16x9: return 16.0 / 9.0;
        case Ratio9x16: return 9.0 / 16.0;
        case RatioFrame: return m_frameMm.width() / m_frameMm.height();
        case RatioCustom: return m_customW / m_customH;
        case RatioFree: return 0;
    }
    return 0;
}

void CropToolDialog::applyAspect() {
    const double a = targetAspect();
    if (a <= 0) return;
    const double area = m_rect.width() * m_rect.height();
    double w = std::sqrt(area * a), h = w / a;
    const double fit = std::min({1.0, m_img.width() / w, m_img.height() / h});
    w *= fit;
    h *= fit;
    QRectF r(m_rect.center() - QPointF(w / 2, h / 2), QSizeF(w, h));
    r.moveLeft(std::clamp(r.left(), 0.0, m_img.width() - w));
    r.moveTop(std::clamp(r.top(), 0.0, m_img.height() - h));
    m_rect = r;
}

void CropToolDialog::syncUi() {
    m_ratioBox->setCurrentIndex(int(m_ratio));
    m_cw->setEnabled(m_ratio == RatioCustom);
    m_ch->setEnabled(m_ratio == RatioCustom);
    QSignalBlocker b1(m_flipHBtn), b2(m_flipVBtn), b3(m_straighten);
    m_flipHBtn->setChecked(m_flipH);
    m_flipVBtn->setChecked(m_flipV);
    m_straighten->setValue(int(std::round(m_angle * 2)));
    m_canvas->update();
}

void CropToolDialog::setRatioPreset(Ratio r) {
    m_ratio = r;
    applyAspect();
    syncUi();
}

void CropToolDialog::setCustomRatio(double w, double h) {
    m_customW = w;
    m_customH = h;
    m_ratio = RatioCustom;
    applyAspect();
    syncUi();
}

void CropToolDialog::setFlip(bool h, bool v) {
    m_flipH = h;
    m_flipV = v;
    syncUi();
}

void CropToolDialog::setStraighten(double deg) {
    m_angle = std::clamp(deg, -45.0, 45.0);
    syncUi();
}

void CropToolDialog::setCropRectPx(const QRectF& r) {
    m_rect = r.intersected(QRectF(QPointF(0, 0), QSizeF(m_img.size())));
    syncUi();
}

void CropToolDialog::reset() {
    m_flipH = m_flipV = false;
    m_angle = 0;
    m_ratio = RatioFrame;
    m_rect = QRectF(QPointF(0, 0), QSizeF(m_img.size()));
    applyAspect();
    syncUi();
}

QTransform CropToolDialog::previewRotation() const {
    QTransform t;
    t.rotate(m_angle);  // same direction as imageToFrame()
    return t;
}

QSizeF CropToolDialog::resultFrameMm() const {
    if (m_ratio == RatioFrame) return m_frameMm;
    const double a = m_rect.width() / m_rect.height();
    const double area = m_frameMm.width() * m_frameMm.height();
    const double w = std::sqrt(area * a);
    return QSizeF(w, area / w);
}

CropState CropToolDialog::resultCrop() const {
    return cropFromSourceRect(m_rect, m_img.size(), resultFrameMm(), m_angle, m_flipH, m_flipV);
}

void applyCropTool(DocumentModel& m, int page, const QString& id, const CropToolDialog& dlg, ImageProvider& prov, DocKind kind) {
    const Document& d = m.doc();
    if (page < 0 || page >= d.pages.size()) return;
    const Element* el = nullptr;
    for (const auto& e : d.pages[page].elements)
        if (e.id == id) el = &e;
    if (!el || el->kind != ElementKind::Image) return;
    const CropState crop = dlg.resultCrop();

    if (kind == DocKind::PhotoDecor && id == QStringLiteral("base")) {
        const auto& ie = std::get<ImageElement>(el->data);
        const ImageInfo inf = prov.info(ie.path);
        const QSize full = inf.exists ? inf.sizePx : dlg.imageSizePx();
        const double fx = double(full.width()) / dlg.imageSizePx().width();
        const QRectF cropPx = dlg.cropRectPx();
        const QSizeF newPage(cropPx.width() * fx / d.settings.dpi * 25.4, cropPx.height() * fx / d.settings.dpi * 25.4);
        const QRectF oldVis = visibleSourcePolygon(ie.crop, dlg.imageSizePx(), el->rectMm.size()).boundingRect();
        const double oldMmPerPx = el->rectMm.width() / oldVis.width();
        const double newMmPerPx = newPage.width() / cropPx.width();
        const double f = newMmPerPx / oldMmPerPx;
        const QPointF offsetMm = (cropPx.topLeft() - oldVis.topLeft()) * oldMmPerPx;
        const CropState newCrop = cropFromSourceRect(cropPx, dlg.imageSizePx(), newPage, crop.rotationDeg, crop.flipH, crop.flipV);
        m.editDocument([&](Document& doc) {
            doc.settings.pageSizeMm = newPage;
            for (auto& e : doc.pages[page].elements) {
                if (e.id == id) {
                    e.rectMm = QRectF(QPointF(0, 0), newPage);
                    std::get<ImageElement>(e.data).crop = newCrop;
                    continue;
                }
                e.rectMm = QRectF((e.rectMm.topLeft() - offsetMm) * f, e.rectMm.size() * f);
                if (auto* t = std::get_if<TextElement>(&e.data)) t->style.sizePt *= f;
            }
        }, QStringLiteral("Cắt ảnh nền"));
        return;
    }
    const QSizeF size = dlg.resultFrameMm();
    const QRectF rect(el->rectMm.center() - QPointF(size.width() / 2, size.height() / 2), size);
    m.editPage(page, [&](Page& p) {
        for (auto& e : p.elements)
            if (e.id == id) {
                e.rectMm = rect;
                std::get<ImageElement>(e.data).crop = crop;
            }
    }, QStringLiteral("Cắt ảnh"));
}

}  // namespace ni
