#include "photo_pool_panel.h"
#include <QButtonGroup>
#include <QDragEnterEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMimeData>
#include <QFileInfo>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollBar>
#include <QStyledItemDelegate>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>
#include "document_model.h"
#include "image_source.h"
#include "photo_meta.h"
#include "photo_tray.h"
#include "theme.h"

namespace ni {

namespace {
enum Roles { PathRole = Qt::UserRole + 1, UseRole, StarRole, ThumbRole };
const QSize kTile(118, 118);

class PoolList : public QListWidget {
public:
    explicit PoolList(const PhotoPoolPanel* owner) : m_owner(owner) {}
protected:
    QMimeData* mimeData(const QList<QListWidgetItem*>& items) const override {
        auto* m = new QMimeData;
        QList<QUrl> urls;
        for (auto* it : items) urls << QUrl::fromLocalFile(it->data(PathRole).toString());
        m->setUrls(urls);
        return m;
    }
    QStringList mimeTypes() const override { return {QStringLiteral("text/uri-list")}; }
    void resizeEvent(QResizeEvent* e) override {
        // tiles fill the panel: as many ~110 px columns as fit, then stretched to the width
        // QListView keeps room for a scroll bar while laying out, so leave it out of the width too
        const int w = viewport()->width() - (verticalScrollBar()->isVisible() ? 0 : style()->pixelMetric(QStyle::PM_ScrollBarExtent)) - 4;
        const int cols = std::max(2, w / 110);
        const int cell = std::max(80, w / cols);
        if (gridSize().width() != cell) setGridSize(QSize(cell, cell));
        QListWidget::resizeEvent(e);
    }
private:
    const PhotoPoolPanel* m_owner;
};

class PoolDelegate : public QStyledItemDelegate {
public:
    explicit PoolDelegate(QListView* view) : QStyledItemDelegate(view), m_view(view) {}
    QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const override { return m_view->gridSize(); }
    void paint(QPainter* p, const QStyleOptionViewItem& opt, const QModelIndex& idx) const override {
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        const QRect r = opt.rect.adjusted(4, 4, -4, -4);
        const int use = idx.data(UseRole).toInt(), stars = idx.data(StarRole).toInt();
        const QPixmap thumb = idx.data(ThumbRole).value<QPixmap>();
        QPainterPath clip;
        clip.addRoundedRect(r, 6, 6);
        p->setClipPath(clip);
        p->fillRect(r, theme::bg2);
        if (!thumb.isNull()) {
            const QPixmap s = thumb.scaled(r.size(), Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
            p->setOpacity(use > 0 ? 0.42 : 1.0);  // what is already in the album steps back
            p->drawPixmap(r.topLeft() - QPoint((s.width() - r.width()) / 2, (s.height() - r.height()) / 2), s);
            p->setOpacity(1.0);
        }
        p->setClipping(false);
        if (opt.state & QStyle::State_Selected) {
            p->setPen(QPen(theme::accent, 2));
            p->setBrush(Qt::NoBrush);
            p->drawRoundedRect(QRectF(r).adjusted(1, 1, -1, -1), 6, 6);
        }
        QFont f = opt.font;
        f.setPixelSize(10);
        f.setBold(true);
        p->setFont(f);
        if (use > 0) {
            const QRectF pill(r.right() - 30, r.top() + 5, 26, 17);
            p->setPen(Qt::NoPen);
            p->setBrush(theme::ok);
            p->drawRoundedRect(pill, 8, 8);
            p->setPen(QColor(0x10, 0x2A, 0x1E));
            p->drawText(pill, Qt::AlignCenter, QStringLiteral("✓%1").arg(use));
        }
        if (stars > 0) {
            const QRectF band(r.left() + 5, r.bottom() - 21, 12.0 * stars + 8, 16);
            p->setPen(Qt::NoPen);
            p->setBrush(QColor(0, 0, 0, 150));
            p->drawRoundedRect(band, 8, 8);
            p->setPen(QColor(0xF4, 0xC4, 0x5A));
            p->drawText(band, Qt::AlignCenter, QString(stars, QChar(0x2605)));
        }
        p->restore();
    }
private:
    QListView* m_view;
};

QToolButton* chip(const QString& name, const QString& text, QButtonGroup* g, int id) {
    auto* b = new QToolButton;
    b->setObjectName(name);
    b->setText(text);
    b->setCheckable(true);
    b->setMinimumHeight(28);
    g->addButton(b, id);
    return b;
}
}  // namespace

PhotoPoolPanel::PhotoPoolPanel(ImageProvider* prov, QWidget* parent) : QWidget(parent), m_prov(prov) {
    setAcceptDrops(true);
    m_pool_.setMaxThreadCount(2);
    auto* v = new QVBoxLayout(this);
    v->setContentsMargins(14, 14, 14, 14);
    v->setSpacing(8);
    auto* head = new QHBoxLayout;
    auto* title = new QLabel(QStringLiteral("Kho ảnh"));
    title->setObjectName("title");
    head->addWidget(title, 1);
    auto* add = new QToolButton;
    add->setObjectName("poolAdd");
    add->setIcon(nicon("plus"));
    add->setToolTip(QStringLiteral("Thêm ảnh vào kho"));
    connect(add, &QToolButton::clicked, this, &PhotoPoolPanel::addRequested);
    head->addWidget(add);
    v->addLayout(head);
    m_summary = new QLabel;
    m_summary->setObjectName("poolSummary");
    m_summary->setProperty("muted", true);
    m_summary->setStyleSheet(QStringLiteral("color:%1;").arg(theme::muted.name()));
    v->addWidget(m_summary);
    m_filters = new QButtonGroup(this);
    auto* chips = new QHBoxLayout;
    chips->setSpacing(4);
    chips->addWidget(chip("filterAll", QStringLiteral("Tất cả"), m_filters, All));
    chips->addWidget(chip("filterUnused", QStringLiteral("Chưa dùng"), m_filters, Unused));
    chips->addWidget(chip("filterUsed", QStringLiteral("Đã dùng"), m_filters, Used));
    chips->addWidget(chip("filterStarred", QStringLiteral("★ 4+"), m_filters, Starred));
    m_filters->button(All)->setChecked(true);
    connect(m_filters, &QButtonGroup::idClicked, this, [this](int id) { setFilter(Filter(id)); });
    v->addLayout(chips);
    auto* list = new PoolList(this);
    m_list = list;
    m_list->setObjectName("poolList");
    m_list->setViewMode(QListView::IconMode);
    m_list->setResizeMode(QListView::Adjust);
    m_list->setMovement(QListView::Static);
    m_list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_list->setDragEnabled(true);
    m_list->setDragDropMode(QAbstractItemView::DragOnly);
    m_list->setGridSize(kTile + QSize(8, 8));
    m_list->setUniformItemSizes(true);
    m_list->setItemDelegate(new PoolDelegate(m_list));
    m_list->setFrameShape(QFrame::NoFrame);
    m_list->setStyleSheet("QListWidget{background:transparent;}");
    v->addWidget(m_list, 1);
    auto* hint = new QLabel(QStringLiteral("Kéo ảnh vào khung trên trang · ảnh đã dùng mờ đi"));
    hint->setStyleSheet(QStringLiteral("color:%1;font-size:11px;").arg(theme::muted.name()));
    v->addWidget(hint);
    m_auto = new QPushButton;
    m_auto->setObjectName("poolAutoAlbum");
    m_auto->setProperty("primary", true);
    m_auto->setIcon(nicon("sparkles"));
    m_auto->setMinimumHeight(36);
    connect(m_auto, &QPushButton::clicked, this, [this] { emit autoAlbumRequested(visiblePhotos()); });
    v->addWidget(m_auto);
    rebuild();
}

PhotoPoolPanel::~PhotoPoolPanel() { stop(); }

void PhotoPoolPanel::stop() {
    ++m_generation;
    m_pool_.clear();
    m_pool_.waitForDone();
}

void PhotoPoolPanel::setDocument(const Document& d) {
    m_pool = d.photoPool;
    m_usage = photoUsage(d);
    for (const auto& page : d.pages)  // photos placed by hand show up too, after the pool
        for (const auto& e : page.elements)
            if (auto* im = std::get_if<ImageElement>(&e.data); im && !im->path.isEmpty() && !m_pool.contains(im->path)) m_pool << im->path;
    QStringList fresh;
    for (const QString& p : m_pool)
        if (!m_thumbs.contains(p)) fresh << p;
    rebuild();
    if (!fresh.isEmpty()) loadMeta(fresh);
}

void PhotoPoolPanel::setFilter(Filter f) {
    m_filter = f;
    if (m_filters->button(f)) m_filters->button(f)->setChecked(true);
    rebuild();
}

QStringList PhotoPoolPanel::visiblePhotos() const {
    QStringList out;
    for (const QString& p : m_pool) {
        const int use = m_usage.value(p);
        const bool keep = m_filter == All || (m_filter == Unused && use == 0) || (m_filter == Used && use > 0) ||
                          (m_filter == Starred && m_rating.value(p) >= 4);
        if (keep) out << p;
    }
    return out;
}

void PhotoPoolPanel::rebuild() {
    const QStringList shown = visiblePhotos();
    m_list->clear();
    for (const QString& p : shown) {
        auto* it = new QListWidgetItem;
        it->setData(PathRole, p);
        it->setData(UseRole, m_usage.value(p));
        it->setData(StarRole, m_rating.value(p));
        it->setData(ThumbRole, m_thumbs.value(p));
        it->setToolTip(QFileInfo(p).fileName());
        m_list->addItem(it);
    }
    int unused = 0;
    for (const QString& p : m_pool) unused += m_usage.value(p) == 0;
    m_summary->setText(m_pool.isEmpty() ? QStringLiteral("Kéo ảnh hoặc cả thư mục vào đây")
                                        : QStringLiteral("%1 ảnh · %2 chưa dùng").arg(m_pool.size()).arg(unused));
    m_auto->setEnabled(!shown.isEmpty());
    m_auto->setText(QStringLiteral("Dàn album (%1 ảnh)").arg(shown.size()));
}

void PhotoPoolPanel::loadMeta(const QStringList& paths) {
    const int gen = m_generation;
    QPointer<PhotoPoolPanel> self(this);
    ImageProvider* prov = m_prov;
    for (const QString& p : paths) {
        m_pool_.start([self, prov, p, gen] {
            if (!self || self->m_generation != gen) return;
            const int stars = readPhotoMeta(p).rating;
            const QImage img = prov->proxy(p, 240);
            QMetaObject::invokeMethod(self, [self, p, stars, img, gen] {
                if (!self || self->m_generation != gen) return;
                self->m_rating[p] = stars;
                self->m_thumbs[p] = QPixmap::fromImage(img);
                for (int i = 0; i < self->m_list->count(); ++i)
                    if (self->m_list->item(i)->data(PathRole).toString() == p) {
                        self->m_list->item(i)->setData(StarRole, stars);
                        self->m_list->item(i)->setData(ThumbRole, self->m_thumbs[p]);
                    }
            }, Qt::QueuedConnection);
        });
    }
}

QMimeData* PhotoPoolPanel::mimeForSelection() const {
    auto* m = new QMimeData;
    QList<QUrl> urls;
    for (auto* it : m_list->selectedItems()) urls << QUrl::fromLocalFile(it->data(PathRole).toString());
    m->setUrls(urls);
    return m;
}

bool PhotoPoolPanel::handleMime(const QMimeData* mime) {
    if (!mime || !mime->hasUrls()) return false;
    QStringList paths;
    for (const QUrl& u : mime->urls())
        if (u.isLocalFile()) paths << u.toLocalFile();
    const QStringList photos = collectPhotos(paths);
    if (photos.isEmpty()) return false;
    emit photosDropped(photos);
    return true;
}

void PhotoPoolPanel::dragEnterEvent(QDragEnterEvent* e) {
    if (e->mimeData()->hasUrls() && e->source() != m_list) e->acceptProposedAction();
}

void PhotoPoolPanel::dropEvent(QDropEvent* e) {
    if (e->source() != m_list && handleMime(e->mimeData())) e->acceptProposedAction();
}

}  // namespace ni
