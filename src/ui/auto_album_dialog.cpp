#include "auto_album_dialog.h"
#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QToolButton>
#include <QToolTip>
#include <QVBoxLayout>
#include "renderer.h"
#include "theme.h"

namespace ni {

// ============================================================ RhythmStrip
RhythmStrip::RhythmStrip(QWidget* parent) : QWidget(parent) {
    setMouseTracking(true);
    setMinimumHeight(150);
}

QColor RhythmStrip::chapterColor(int c) {
    static const QColor palette[] = {QColor(0xE3, 0xA3, 0x5F), QColor(0x8F, 0xB8, 0xA8), QColor(0xD9, 0x8C, 0x9A), QColor(0x9F, 0xA8, 0xE0),
                                     QColor(0xC9, 0xB7, 0x7A), QColor(0x7F, 0xB3, 0xD5), QColor(0xD4, 0xA2, 0xD8)};
    return palette[c % 7];
}

void RhythmStrip::setPlan(const AlbumPlan& p) {
    m_plan = p;
    update();
}

QRectF RhythmStrip::barRect(int i) const {
    const int n = std::max(1, barCount());
    const double left = 4, right = width() - 4, top = 18, bottom = height() - 44;
    const double slot = (right - left) / n, w = std::max(1.5, slot * 0.72);
    const int maxPer = std::max(1, m_plan.maxPer);
    const double h = (bottom - top) * (0.18 + 0.82 * double(m_plan.spreads[i].images.size()) / maxPer);
    return QRectF(left + i * slot + (slot - w) / 2, bottom - h, w, h);
}

void RhythmStrip::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const double bottom = height() - 44;
    p.setPen(QPen(theme::border, 1));
    p.drawLine(QPointF(4, bottom + 0.5), QPointF(width() - 4, bottom + 0.5));
    if (m_plan.spreads.isEmpty()) {
        p.setPen(theme::muted);
        p.drawText(rect(), Qt::AlignCenter, QStringLiteral("Thêm ảnh để thấy nhịp album"));
        return;
    }
    for (int i = 0; i < barCount(); ++i) {
        const auto& s = m_plan.spreads[i];
        const QRectF r = barRect(i);
        QColor c = s.mono ? QColor(0x8A, 0x8B, 0x90) : chapterColor(s.chapter);
        QPainterPath path;
        path.addRoundedRect(r, std::min(3.0, r.width() / 2), std::min(3.0, r.width() / 2));
        QLinearGradient g(r.topLeft(), r.bottomLeft());
        g.setColorAt(0, c.lighter(115));
        g.setColorAt(1, c.darker(125));
        p.fillPath(path, g);
        if (s.hero) {
            p.setPen(theme::text);
            QFont f = font();
            f.setPixelSize(10);
            p.setFont(f);
            p.drawText(QRectF(r.center().x() - 8, r.top() - 15, 16, 14), Qt::AlignCenter, QStringLiteral("★"));
        }
    }
    // chapters: a coloured rule under their bars, start time below
    QFont f = font();
    f.setPixelSize(11);
    p.setFont(f);
    for (const auto& ch : m_plan.chapters) {
        if (ch.spreads == 0) continue;
        const QRectF a = barRect(ch.firstSpread), b = barRect(ch.firstSpread + ch.spreads - 1);
        p.setPen(QPen(chapterColor(ch.index), 2, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(a.left(), bottom + 8), QPointF(b.right(), bottom + 8));
        p.setPen(theme::muted);
        const QString label = ch.start.isValid() ? ch.start.toString("HH:mm") : QStringLiteral("Chương %1").arg(ch.index + 1);
        p.drawText(QRectF(a.left(), bottom + 13, std::max(60.0, b.right() - a.left()), 16), Qt::AlignLeft | Qt::AlignVCenter, label);
    }
}

void RhythmStrip::mouseMoveEvent(QMouseEvent* e) {
    for (int i = 0; i < barCount(); ++i) {
        const QRectF r = barRect(i);
        if (e->position().x() >= r.left() - 2 && e->position().x() <= r.right() + 2) {
            const auto& s = m_plan.spreads[i];
            QString tip = QStringLiteral("Tờ %1 · %2 ảnh").arg(i + 1).arg(s.images.size());
            if (s.hero) tip += QStringLiteral(" · ảnh nổi bật ★");
            if (s.mono) tip += QStringLiteral(" · trắng đen");
            QToolTip::showText(e->globalPosition().toPoint(), tip, this);
            return;
        }
    }
    QToolTip::hideText();
}

// ============================================================ AutoAlbumDialog
namespace {
QLabel* section(const QString& t) {
    auto* l = new QLabel(t.toUpper());
    l->setObjectName("sectionTitle");
    return l;
}
QToolButton* segment(const QString& name, const QString& text, const QString& icon, QButtonGroup* g, int id) {
    auto* b = new QToolButton;
    b->setObjectName(name);
    b->setText(text);
    if (!icon.isEmpty()) b->setIcon(nicon(icon));
    b->setToolButtonStyle(icon.isEmpty() ? Qt::ToolButtonTextOnly : Qt::ToolButtonTextBesideIcon);
    b->setCheckable(true);
    b->setMinimumHeight(34);
    b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    g->addButton(b, id);
    return b;
}
QLabel* stat(const QString& name, QVBoxLayout** captionHost, const QString& caption) {
    auto* box = new QWidget;
    box->setObjectName("statCard");
    box->setAttribute(Qt::WA_StyledBackground);
    box->setStyleSheet(QStringLiteral("#statCard{background:%1;border:1px solid %2;border-radius:10px;}").arg(theme::bg2.name(), theme::border.name()));
    auto* v = new QVBoxLayout(box);
    v->setContentsMargins(14, 10, 14, 10);
    v->setSpacing(0);
    auto* n = new QLabel("–");
    n->setObjectName(name);
    n->setStyleSheet("font-size:30px;font-weight:300;");
    auto* c = new QLabel(caption);
    c->setObjectName("muted");
    v->addWidget(n);
    v->addWidget(c);
    *captionHost = v;
    n->setProperty("card", QVariant::fromValue<QObject*>(box));
    return n;
}
}  // namespace

AutoAlbumDialog::AutoAlbumDialog(const TemplateLibrary* lib, const DocSettings& s, ImageProvider* prov, QWidget* parent)
    : QDialog(parent), m_lib(lib), m_settings(s), m_prov(prov) {
    setWindowTitle(QStringLiteral("Dàn album tự động"));
    resize(1080, 700);
    m_pool.setMaxThreadCount(2);
    m_previewTimer.setSingleShot(true);
    m_previewTimer.setInterval(350);
    connect(&m_previewTimer, &QTimer::timeout, this, &AutoAlbumDialog::schedulePreviews);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    auto* head = new QWidget;
    head->setObjectName("topbar");
    auto* hl = new QHBoxLayout(head);
    hl->setContentsMargins(22, 16, 22, 16);
    auto* icon = new QLabel;
    icon->setPixmap(niconPixmap("book-open", 26, theme::accent));
    hl->addWidget(icon);
    auto* titles = new QVBoxLayout;
    auto* title = new QLabel(QStringLiteral("Dàn album tự động"));
    title->setObjectName("title");
    title->setStyleSheet("font-size:18px;font-weight:600;");
    m_subtitle = new QLabel;
    m_subtitle->setObjectName("muted");
    titles->addWidget(title);
    titles->addWidget(m_subtitle);
    hl->addLayout(titles, 1);
    root->addWidget(head);

    auto* body = new QHBoxLayout;
    body->setContentsMargins(0, 0, 0, 0);
    body->setSpacing(0);
    body->addWidget(buildOptions());
    body->addWidget(buildPreview(), 1);
    root->addLayout(body, 1);

    auto* foot = new QWidget;
    foot->setObjectName("bottombar");
    auto* fl = new QHBoxLayout(foot);
    fl->setContentsMargins(22, 12, 22, 12);
    auto* hint = new QLabel(QStringLiteral("Dàn xong vẫn chỉnh từng tờ được · Ctrl+Z để quay lại"));
    hint->setObjectName("muted");
    fl->addWidget(hint, 1);
    auto* cancel = new QPushButton(QStringLiteral("Huỷ"));
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    m_apply = new QPushButton(QStringLiteral("Dàn album"));
    m_apply->setObjectName("applyButton");
    m_apply->setProperty("primary", true);
    m_apply->setMinimumWidth(180);
    m_apply->setIcon(nicon("sparkles"));
    connect(m_apply, &QPushButton::clicked, this, &QDialog::accept);
    fl->addWidget(cancel);
    fl->addWidget(m_apply);
    root->addWidget(foot);
    replan();
}

AutoAlbumDialog::~AutoAlbumDialog() {
    ++m_generation;
    m_pool.clear();
    m_pool.waitForDone();
}

QWidget* AutoAlbumDialog::buildOptions() {
    auto* scroll = new QScrollArea;
    scroll->setObjectName("panel");
    scroll->setWidgetResizable(true);
    scroll->setFixedWidth(360);
    scroll->setFrameShape(QFrame::NoFrame);
    auto* w = new QWidget;
    auto* v = new QVBoxLayout(w);
    v->setContentsMargins(20, 12, 20, 16);
    v->setSpacing(6);

    v->addWidget(section(QStringLiteral("Bạn muốn")));
    m_mode = new QButtonGroup(this);
    auto* modes = new QHBoxLayout;
    modes->setSpacing(6);
    modes->addWidget(segment("modeNew", QStringLiteral("Dàn mới"), "layout-template", m_mode, 0));
    modes->addWidget(segment("modeAppend", QStringLiteral("Thêm vào cuối"), "plus", m_mode, 1));
    m_mode->button(0)->setChecked(true);
    v->addLayout(modes);

    v->addWidget(section(QStringLiteral("Độ dày album")));
    m_density = new QButtonGroup(this);
    auto* dens = new QHBoxLayout;
    dens->setSpacing(6);
    dens->addWidget(segment("densityAiry", QStringLiteral("Thoáng"), "", m_density, int(AlbumDensity::Airy)));
    dens->addWidget(segment("densityBalanced", QStringLiteral("Vừa"), "", m_density, int(AlbumDensity::Balanced)));
    dens->addWidget(segment("densityDense", QStringLiteral("Dày"), "", m_density, int(AlbumDensity::Dense)));
    m_density->button(int(AlbumDensity::Balanced))->setChecked(true);
    v->addLayout(dens);

    auto* grid = new QGridLayout;
    grid->setHorizontalSpacing(10);
    grid->setVerticalSpacing(8);
    m_spreadsAuto = new QCheckBox(QStringLiteral("Tự tính số tờ"));
    m_spreadsAuto->setObjectName("spreadsAuto");
    m_spreadsAuto->setChecked(true);
    m_spreads = new QSpinBox;
    m_spreads->setObjectName("spreadsSpin");
    m_spreads->setRange(1, 200);
    m_spreads->setValue(30);
    m_spreads->setSuffix(QStringLiteral(" tờ"));
    m_spreads->setEnabled(false);
    grid->addWidget(m_spreadsAuto, 0, 0);
    grid->addWidget(m_spreads, 0, 1);
    auto* perLabel = new QLabel(QStringLiteral("Ảnh mỗi tờ"));
    m_minPer = new QSpinBox;
    m_minPer->setObjectName("minPer");
    m_minPer->setRange(1, 10);
    m_minPer->setValue(1);
    m_maxPer = new QSpinBox;
    m_maxPer->setObjectName("maxPer");
    m_maxPer->setRange(1, 12);
    m_maxPer->setValue(8);
    auto* per = new QHBoxLayout;
    per->addWidget(m_minPer);
    per->addWidget(new QLabel(QStringLiteral("đến")));
    per->addWidget(m_maxPer);
    grid->addWidget(perLabel, 1, 0);
    grid->addLayout(per, 1, 1);
    m_order = new QComboBox;
    m_order->setObjectName("orderBox");
    m_order->addItem(QStringLiteral("Giờ chụp"));
    m_order->addItem(QStringLiteral("Thứ tự đã chọn"));
    grid->addWidget(new QLabel(QStringLiteral("Xếp theo")), 2, 0);
    grid->addWidget(m_order, 2, 1);
    v->addLayout(grid);

    v->addWidget(section(QStringLiteral("Kể chuyện")));
    auto story = [&](QCheckBox*& box, const char* name, const QString& text, const QString& help, QSpinBox* extra = nullptr) {
        box = new QCheckBox(text);
        box->setObjectName(name);
        box->setChecked(true);
        auto* h = new QHBoxLayout;
        h->addWidget(box, 1);
        if (extra) h->addWidget(extra);
        v->addLayout(h);
        auto* hl = new QLabel(help);
        hl->setObjectName("muted");
        hl->setWordWrap(true);
        hl->setStyleSheet("font-size:11px;padding-left:26px;padding-bottom:4px;");
        v->addWidget(hl);
    };
    m_gap = new QSpinBox;
    m_gap->setObjectName("gapSpin");
    m_gap->setRange(5, 240);
    m_gap->setValue(25);
    m_gap->setSuffix(QStringLiteral(" phút"));
    story(m_chapters, "chaptersCheck", QStringLiteral("Chia chương khi nghỉ chụp quá"), QStringLiteral("Mỗi chương (chuẩn bị, lễ, tiệc…) không lẫn sang chương khác"), m_gap);
    story(m_openers, "openersCheck", QStringLiteral("Mở chương bằng trang có tiêu đề"), QStringLiteral("Dùng bố cục có chữ chương ở tờ đầu mỗi chương"));
    m_heroStars = new QSpinBox;
    m_heroStars->setObjectName("heroStars");
    m_heroStars->setRange(1, 5);
    m_heroStars->setValue(4);
    m_heroStars->setSuffix(QStringLiteral(" ★"));
    story(m_hero, "heroCheck", QStringLiteral("Ảnh từ"), QStringLiteral("được trọn một tờ (sao đánh trong Bridge / Lightroom)"), m_heroStars);
    story(m_mono, "monoCheck", QStringLiteral("Ảnh trắng đen thành tờ riêng"), QStringLiteral("Gom ảnh trắng đen ở cuối chương của nó"));
    v->addStretch(1);
    scroll->setWidget(w);

    auto changed = [this] { replan(); };
    connect(m_mode, &QButtonGroup::idClicked, this, changed);
    connect(m_density, &QButtonGroup::idClicked, this, changed);
    connect(m_spreadsAuto, &QCheckBox::toggled, this, [this](bool on) {
        m_spreads->setEnabled(!on);
        replan();
    });
    for (QSpinBox* s : {m_spreads, m_minPer, m_maxPer, m_gap, m_heroStars}) connect(s, &QSpinBox::valueChanged, this, changed);
    connect(m_minPer, &QSpinBox::valueChanged, this, [this](int v) { if (m_maxPer->value() < v) m_maxPer->setValue(v); });
    connect(m_maxPer, &QSpinBox::valueChanged, this, [this](int v) { if (m_minPer->value() > v) m_minPer->setValue(v); });
    connect(m_order, &QComboBox::currentIndexChanged, this, changed);
    for (QCheckBox* c : {m_chapters, m_openers, m_hero, m_mono}) connect(c, &QCheckBox::toggled, this, changed);
    return scroll;
}

QWidget* AutoAlbumDialog::buildPreview() {
    auto* w = new QWidget;
    auto* v = new QVBoxLayout(w);
    v->setContentsMargins(24, 18, 24, 12);
    v->setSpacing(12);
    auto* stats = new QHBoxLayout;
    stats->setSpacing(10);
    QVBoxLayout* host = nullptr;
    m_statSpreads = stat("statSpreads", &host, QStringLiteral("tờ"));
    stats->addWidget(qobject_cast<QWidget*>(m_statSpreads->property("card").value<QObject*>()));
    m_statPages = stat("statPages", &host, QStringLiteral("trang"));
    stats->addWidget(qobject_cast<QWidget*>(m_statPages->property("card").value<QObject*>()));
    m_statPer = stat("statPer", &host, QStringLiteral("ảnh mỗi tờ"));
    stats->addWidget(qobject_cast<QWidget*>(m_statPer->property("card").value<QObject*>()));
    m_statChapters = stat("statChapters", &host, QStringLiteral("chương"));
    stats->addWidget(qobject_cast<QWidget*>(m_statChapters->property("card").value<QObject*>()));
    v->addLayout(stats);

    v->addWidget(section(QStringLiteral("Nhịp album")));
    m_rhythm = new RhythmStrip;
    m_rhythm->setObjectName("rhythm");
    v->addWidget(m_rhythm);
    m_chapterList = new QLabel;
    m_chapterList->setObjectName("muted");
    m_chapterList->setWordWrap(true);
    m_chapterList->setTextFormat(Qt::RichText);
    v->addWidget(m_chapterList);
    m_notes = new QLabel;
    m_notes->setObjectName("notes");
    m_notes->setWordWrap(true);
    m_notes->setStyleSheet(QStringLiteral("color:%1;background:#2E2619;border-radius:8px;padding:8px 10px;").arg(theme::accent.name()));
    m_notes->hide();
    v->addWidget(m_notes);

    v->addWidget(section(QStringLiteral("Những tờ đầu")));
    auto* strip = new QWidget;
    auto* grid = new QGridLayout(strip);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setSpacing(10);
    for (int i = 0; i < 6; ++i) {
        auto* tile = new QLabel;
        tile->setObjectName("previewTile");
        tile->setAlignment(Qt::AlignCenter);
        tile->setMinimumSize(170, 120);
        tile->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        tile->setStyleSheet(QStringLiteral("background:%1;border-radius:8px;color:%2;").arg(theme::bg2.name(), theme::muted.name()));
        grid->addWidget(tile, i / 3, i % 3);
        m_previewTiles << tile;
    }
    v->addWidget(strip, 1);
    return w;
}

AlbumOptions AutoAlbumDialog::options() const {
    AlbumOptions o;
    o.spreads = m_spreadsAuto->isChecked() ? 0 : m_spreads->value();
    o.minPerSpread = m_minPer->value();
    o.maxPerSpread = m_maxPer->value();
    o.density = AlbumDensity(m_density->checkedId());
    o.byTime = m_order->currentIndex() == 0;
    o.chapters = m_chapters->isChecked();
    o.chapterGapMinutes = m_gap->value();
    o.monoTogether = m_mono->isChecked();
    o.starHeroes = m_hero->isChecked();
    o.heroStars = m_heroStars->value();
    o.chapterOpeners = m_openers->isChecked();
    return o;
}

bool AutoAlbumDialog::appendMode() const { return m_mode->checkedId() == 1; }

void AutoAlbumDialog::setPhotos(const QVector<AlbumPhoto>& photos) {
    m_photos = photos;
    replan();
}

void AutoAlbumDialog::loadPhotos(const QStringList& paths) {
    const int gen = ++m_generation;
    m_subtitle->setText(QStringLiteral("Đang đọc %1 ảnh (giờ chụp, sao, trắng đen)…").arg(paths.size()));
    m_apply->setEnabled(false);
    QPointer<AutoAlbumDialog> self(this);
    m_pool.start([self, paths, gen] {
        QVector<AlbumPhoto> out;
        out.reserve(paths.size());
        for (const QString& p : paths) {
            if (!self || self->m_generation != gen) return;
            out << loadAlbumPhoto(p);
        }
        QMetaObject::invokeMethod(self, [self, out, gen] {
            if (!self || self->m_generation != gen) return;
            self->setPhotos(out);
        }, Qt::QueuedConnection);
    });
}

void AutoAlbumDialog::replan() {
    m_plan = m_lib ? planAlbumSmart(m_photos, *m_lib, m_settings, options()) : AlbumPlan{};
    const int n = int(m_plan.spreads.size());
    const QSizeF page = m_settings.pageSizeMm;
    m_subtitle->setText(QStringLiteral("%1 ảnh · album %2×%3 cm%4").arg(m_photos.size()).arg(qRound(page.width() / 10)).arg(qRound(page.height() / 10))
                            .arg(m_settings.spread ? QStringLiteral(" · trang đôi") : QString()));
    m_statSpreads->setText(QString::number(n));
    m_statPages->setText(QString::number(m_settings.spread ? n * 2 : n));
    m_statPer->setText(n ? (m_plan.minPer == m_plan.maxPer ? QString::number(m_plan.minPer) : QStringLiteral("%1–%2").arg(m_plan.minPer).arg(m_plan.maxPer)) : "–");
    m_statChapters->setText(QString::number(m_plan.chapters.size()));
    m_rhythm->setPlan(m_plan);
    QStringList parts;
    for (const auto& c : m_plan.chapters) {
        const QString col = RhythmStrip::chapterColor(c.index).name();
        const QString time = c.start.isValid() ? QStringLiteral("%1–%2").arg(c.start.toString("HH:mm"), c.end.toString("HH:mm")) : QString();
        parts << QStringLiteral("<span style='color:%1'>●</span> %2 · %3 ảnh · %4 tờ").arg(col, time).arg(c.photos).arg(c.spreads);
    }
    m_chapterList->setText(parts.join(QStringLiteral("&nbsp;&nbsp;&nbsp;")));
    m_notes->setVisible(!m_plan.notes.isEmpty());
    m_notes->setText(QStringLiteral("Để vừa %1 tờ: %2.").arg(m_spreads->value()).arg(m_plan.notes.join(QStringLiteral(", ")).toLower()));
    m_apply->setEnabled(n > 0);
    m_apply->setText(n ? QStringLiteral("%1 album · %2 tờ").arg(appendMode() ? QStringLiteral("Thêm vào") : QStringLiteral("Dàn")).arg(n)
                       : QStringLiteral("Dàn album"));
    m_previewTimer.start();
}

void AutoAlbumDialog::schedulePreviews() {
    const int gen = ++m_generation;
    for (int i = 0; i < m_previewTiles.size(); ++i) {
        m_previewTiles[i]->setPixmap({});
        m_previewTiles[i]->setText(i < m_plan.spreads.size() ? QStringLiteral("…") : QString());
    }
    if (!m_lib || !m_prov) return;
    QPointer<AutoAlbumDialog> self(this);
    for (int i = 0; i < std::min<int>(int(m_previewTiles.size()), int(m_plan.spreads.size())); ++i) {
        const PlannedSpread sp = m_plan.spreads[i];
        const Template* t = m_lib->byId(sp.templateId);
        if (!t) continue;
        const Template tpl = *t;
        const DocSettings settings = m_settings;
        ImageProvider* prov = m_prov;
        const int width = std::max(260, m_previewTiles[i]->width());
        m_pool.start([self, sp, tpl, settings, prov, i, gen, width] {
            if (!self || self->m_generation != gen) return;
            Document d;
            d.settings = settings;
            Page page;
            page.id = newId();
            applyTemplate(page, settings, tpl, sp.images, *prov, nullptr);
            d.pages << page;
            RenderOptions o;
            o.preview = true;
            o.includeBleed = false;
            o.proxyMaxEdge = 320;
            o.drawLogo = false;
            o.dpi = std::max(8, int(width / (d.canvasSizeMm().width() / 25.4)));
            const QImage img = renderPage(d, 0, *prov, o);
            QMetaObject::invokeMethod(self, [self, img, i, gen] {
                if (!self || self->m_generation != gen || i >= self->m_previewTiles.size()) return;
                QLabel* tile = self->m_previewTiles[i];
                tile->setText({});
                tile->setPixmap(QPixmap::fromImage(img).scaled(tile->size() - QSize(8, 8), Qt::KeepAspectRatio, Qt::SmoothTransformation));
            }, Qt::QueuedConnection);
        });
    }
}

}  // namespace ni
