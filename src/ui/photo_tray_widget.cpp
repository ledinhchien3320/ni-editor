#include "photo_tray_widget.h"
#include <QApplication>
#include <QDragEnterEvent>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMimeData>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QPushButton>
#include <QStyledItemDelegate>
#include <QThreadPool>
#include <QToolButton>
#include <QVBoxLayout>
#include "photo_tray.h"
#include "theme.h"

namespace ni {

namespace {
constexpr int kThumbW = 132, kThumbH = 92;
enum Role { PathRole = Qt::UserRole + 1, StatusRole, CurrentRole, ThumbRole };

class TrayDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const override { return {kThumbW + 12, kThumbH + 30}; }
    void paint(QPainter* p, const QStyleOptionViewItem& opt, const QModelIndex& idx) const override {
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        p->setRenderHint(QPainter::SmoothPixmapTransform);
        const QRect cell = opt.rect.adjusted(6, 6, -6, -24);
        const bool current = idx.data(CurrentRole).toBool();
        const bool selected = opt.state & QStyle::State_Selected;
        const bool hover = opt.state & QStyle::State_MouseOver;
        QPainterPath clip;
        clip.addRoundedRect(cell, 6, 6);
        p->fillPath(clip, theme::bg2);
        const QImage img = idx.data(ThumbRole).value<QImage>();
        if (!img.isNull()) {
            p->setClipPath(clip);
            const QSizeF s = QSizeF(img.size()).scaled(cell.size(), Qt::KeepAspectRatioByExpanding);
            p->drawImage(QRectF(cell.center() - QPointF(s.width() / 2, s.height() / 2), s), img);
            p->setClipping(false);
        }
        if (current || selected || hover) {
            p->setPen(QPen(current ? theme::accent : selected ? theme::select : QColor(0x60, 0x62, 0x69), current ? 2.5 : 2));
            p->setBrush(Qt::NoBrush);
            p->drawRoundedRect(QRectF(cell).adjusted(-1, -1, 1, 1), 7, 7);
        }
        const auto status = TrayStatus(idx.data(StatusRole).toInt());
        if (status != TrayStatus::New) {
            const QRectF b(cell.right() - 22, cell.top() + 4, 18, 18);
            p->setPen(Qt::NoPen);
            p->setBrush(status == TrayStatus::Done ? theme::ok : theme::accent);
            p->drawEllipse(b);
            p->drawPixmap(b.adjusted(3, 3, -3, -3).toRect(), niconPixmap(status == TrayStatus::Done ? "check" : "circle-dot", 12, QColor(0x10, 0x10, 0x10)));
        }
        p->setPen(current ? theme::text : theme::muted);
        QFont f = opt.font;
        f.setPixelSize(11);
        p->setFont(f);
        const QRect textRect(opt.rect.left() + 6, cell.bottom() + 4, opt.rect.width() - 12, 16);
        p->drawText(textRect, Qt::AlignHCenter | Qt::AlignVCenter, p->fontMetrics().elidedText(idx.data(Qt::DisplayRole).toString(), Qt::ElideMiddle, textRect.width()));
        p->restore();
    }
};
}  // namespace

PhotoTrayWidget::PhotoTrayWidget(ImageProvider* prov, QWidget* parent) : QWidget(parent), m_prov(prov) {
    setObjectName("bottombar");
    setAttribute(Qt::WA_StyledBackground);
    setAcceptDrops(true);
    m_thumbs.setMaxThreadCount(2);
    auto* lay = new QHBoxLayout(this);
    lay->setContentsMargins(12, 8, 12, 8);
    lay->setSpacing(12);

    auto* left = new QVBoxLayout;
    auto* title = new QLabel(QStringLiteral("Khay ảnh"));
    title->setObjectName("title");
    m_summary = new QLabel;
    m_summary->setObjectName("muted");
    auto* add = new QPushButton(nicon("image-plus"), QStringLiteral(" Thêm ảnh"));
    add->setToolTip(QStringLiteral("Thêm ảnh hoặc kéo thả ảnh / thư mục vào khay"));
    connect(add, &QPushButton::clicked, this, &PhotoTrayWidget::addRequested);
    left->addWidget(title);
    left->addWidget(m_summary);
    left->addStretch();
    left->addWidget(add);
    lay->addLayout(left);

    auto* mid = new QWidget;
    auto* midLay = new QVBoxLayout(mid);
    midLay->setContentsMargins(0, 0, 0, 0);
    m_list = new QListWidget;
    m_list->setObjectName("trayList");
    m_list->setViewMode(QListView::IconMode);
    m_list->setFlow(QListView::LeftToRight);
    m_list->setWrapping(false);
    m_list->setMovement(QListView::Static);
    m_list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_list->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_list->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setMouseTracking(true);
    m_list->setItemDelegate(new TrayDelegate(m_list));
    m_list->setFixedHeight(kThumbH + 46);
    m_list->setAcceptDrops(false);
    m_empty = new QLabel(QStringLiteral("Kéo ảnh hoặc cả thư mục ảnh vào đây để bắt đầu decor"));
    m_empty->setObjectName("muted");
    m_empty->setAlignment(Qt::AlignCenter);
    midLay->addWidget(m_list);
    midLay->addWidget(m_empty);
    lay->addWidget(mid, 1);
    connect(m_list, &QListWidget::itemClicked, this, [this](QListWidgetItem* it) {
        if (QApplication::keyboardModifiers() & (Qt::ControlModifier | Qt::ShiftModifier | Qt::MetaModifier)) return;  // picking photos to sync
        emit photoActivated(it->data(PathRole).toString());
    });
    connect(m_list, &QListWidget::itemSelectionChanged, this, [this] {
        const int n = int(selectedForSync().size());
        m_sync->setEnabled(n > 0);
        m_sync->setText(n > 0 ? QStringLiteral(" Đồng bộ (%1)").arg(n) : QStringLiteral(" Đồng bộ"));
    });

    auto* right = new QVBoxLayout;
    m_pending = new QLabel;
    m_pending->setObjectName("muted");
    m_sync = new QPushButton(nicon("refresh-cw"), QStringLiteral(" Đồng bộ"));
    m_sync->setToolTip(QStringLiteral("Giữ Ctrl và bấm chọn các ảnh khác trong khay, rồi bấm Đồng bộ để chúng nhận cùng phần decor với ảnh đang mở"));
    m_sync->setEnabled(false);
    connect(m_sync, &QPushButton::clicked, this, [this] { emit syncRequested(selectedForSync()); });
    m_next = new QPushButton(QStringLiteral("Lưu && ảnh tiếp  →"));
    m_next->setObjectName("primary");
    m_next->setToolTip(QStringLiteral("Xuất ảnh vào thư mục Namitaly Decor (chạy nền) và mở ảnh kế tiếp · Ctrl+Enter"));
    m_next->setMinimumHeight(36);
    connect(m_next, &QPushButton::clicked, this, &PhotoTrayWidget::saveAndNextRequested);
    right->addWidget(m_pending);
    right->addStretch();
    right->addWidget(m_sync);
    right->addWidget(m_next);
    lay->addLayout(right);
    updateSummary();
}

PhotoTrayWidget::~PhotoTrayWidget() { stopThumbnails(); }

void PhotoTrayWidget::stopThumbnails() {
    m_thumbs.clear();
    m_thumbs.waitForDone();
}

QStringList PhotoTrayWidget::photos() const {
    QStringList out;
    for (int i = 0; i < m_list->count(); ++i) out << m_list->item(i)->data(PathRole).toString();
    return out;
}

QListWidgetItem* PhotoTrayWidget::itemFor(const QString& p) const {
    for (int i = 0; i < m_list->count(); ++i)
        if (m_list->item(i)->data(PathRole).toString() == p) return m_list->item(i);
    return nullptr;
}

QStringList PhotoTrayWidget::addPhotos(const QStringList& paths) {
    QStringList added;
    for (const QString& p : paths) {
        if (itemFor(p)) continue;
        auto* it = new QListWidgetItem(QFileInfo(p).fileName());
        it->setData(PathRole, p);
        it->setData(StatusRole, int(trayStatus(p)));
        it->setToolTip(p);
        m_list->addItem(it);
        added << p;
        loadThumb(p);
    }
    updateSummary();
    if (!added.isEmpty()) emit photosAdded(added);
    return added;
}

void PhotoTrayWidget::loadThumb(const QString& photo) {
    QPointer<PhotoTrayWidget> self(this);
    ImageProvider* prov = m_prov;
    m_thumbs.start([self, prov, photo] {
        const QImage img = prov->proxy(photo, 360);
        QMetaObject::invokeMethod(qApp, [self, photo, img] {
            if (!self) return;
            if (auto* it = self->itemFor(photo)) it->setData(ThumbRole, img);
        }, Qt::QueuedConnection);
    });
}

void PhotoTrayWidget::setCurrentPhoto(const QString& p) {
    m_current = p;
    for (int i = 0; i < m_list->count(); ++i) {
        auto* it = m_list->item(i);
        const bool cur = it->data(PathRole).toString() == p;
        it->setData(CurrentRole, cur);
        if (cur) m_list->scrollToItem(it);
    }
    m_list->clearSelection();
}

QString PhotoTrayWidget::nextAfter(const QString& p) const {
    const QStringList all = photos();
    const int i = int(all.indexOf(p));
    for (int k = 1; k < all.size(); ++k) {
        const QString c = all[(i + k) % all.size()];
        if (trayStatus(c) != TrayStatus::Done) return c;
    }
    return i + 1 < all.size() ? all[i + 1] : QString();
}

QStringList PhotoTrayWidget::selectedForSync() const {
    QStringList out;
    for (auto* it : m_list->selectedItems())
        if (it->data(PathRole).toString() != m_current) out << it->data(PathRole).toString();
    return out;
}

void PhotoTrayWidget::refreshStatus(const QString& p) {
    if (auto* it = itemFor(p)) it->setData(StatusRole, int(trayStatus(p)));
    updateSummary();
}

void PhotoTrayWidget::setPendingExports(int n) {
    m_pending->setText(n > 0 ? QStringLiteral("Đang xuất %1 ảnh…").arg(n) : QString());
}

void PhotoTrayWidget::updateSummary() {
    int done = 0;
    for (int i = 0; i < m_list->count(); ++i) done += m_list->item(i)->data(StatusRole).toInt() == int(TrayStatus::Done);
    m_summary->setText(m_list->count() ? QStringLiteral("%1 / %2 ảnh đã xong").arg(done).arg(m_list->count()) : QStringLiteral("Chưa có ảnh"));
    m_list->setVisible(m_list->count() > 0);
    m_empty->setVisible(m_list->count() == 0);
    m_next->setEnabled(m_list->count() > 0);
}

bool PhotoTrayWidget::handleMime(const QMimeData* mime) {
    if (!mime || !mime->hasUrls()) return false;
    QStringList paths;
    for (const QUrl& u : mime->urls()) if (u.isLocalFile()) paths << u.toLocalFile();
    const QStringList photos = collectPhotos(paths);
    if (photos.isEmpty()) return false;
    addPhotos(photos);
    return true;
}

void PhotoTrayWidget::dragEnterEvent(QDragEnterEvent* e) {
    if (e->mimeData()->hasUrls()) e->acceptProposedAction();
}

void PhotoTrayWidget::dropEvent(QDropEvent* e) {
    if (handleMime(e->mimeData())) e->acceptProposedAction();
}

}  // namespace ni
