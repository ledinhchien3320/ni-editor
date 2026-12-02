#include "template_browser.h"
#include <QApplication>
#include <QButtonGroup>
#include <QComboBox>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMimeData>
#include <QPainter>
#include <QPainterPath>
#include <QSettings>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QStyledItemDelegate>
#include <QSvgRenderer>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <cmath>
#include "flow_layout.h"
#include "paths.h"
#include "theme.h"

namespace ni {

namespace {
enum Role { IdRole = Qt::UserRole, FavRole = Qt::UserRole + 1 };
constexpr int kIcon = 156;

class TemplateList : public QListWidget {
public:
    explicit TemplateList(bool draggable) {
        setViewMode(QListView::IconMode);
        setResizeMode(QListView::Adjust);
        setMovement(QListView::Static);
        setIconSize(QSize(kIcon, kIcon));
        setGridSize(QSize(kIcon + 14, kIcon + 34));
        setUniformItemSizes(true);
        setDragEnabled(draggable);
        setSelectionMode(QAbstractItemView::SingleSelection);
        setMouseTracking(true);
        setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        setContextMenuPolicy(Qt::CustomContextMenu);
    }

protected:
    QMimeData* mimeData(const QList<QListWidgetItem*>& items) const override {
        auto* m = new QMimeData;
        if (!items.isEmpty()) m->setData(TemplateBrowser::kMime, items.first()->data(IdRole).toString().toUtf8());
        return m;
    }
    QStringList mimeTypes() const override { return {TemplateBrowser::kMime}; }
};

class TileDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const override { return {kIcon + 10, kIcon + 30}; }
    void paint(QPainter* p, const QStyleOptionViewItem& opt, const QModelIndex& idx) const override {
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        p->setRenderHint(QPainter::SmoothPixmapTransform);
        const QRect tile = opt.rect.adjusted(5, 5, -5, -25);
        const bool hover = opt.state & QStyle::State_MouseOver, sel = opt.state & QStyle::State_Selected;
        QPainterPath clip;
        clip.addRoundedRect(tile, 8, 8);
        p->fillPath(clip, QColor(0x26, 0x27, 0x2C));
        const QIcon icon = idx.data(Qt::DecorationRole).value<QIcon>();
        if (!icon.isNull()) {
            const QPixmap pm = icon.pixmap(QSize(kIcon, kIcon) * 2);
            QSizeF s = QSizeF(pm.size()).scaled(QSizeF(tile.size()) - QSizeF(14, 14), Qt::KeepAspectRatio);
            p->setClipPath(clip);
            p->drawPixmap(QRectF(QPointF(tile.center()) - QPointF(s.width() / 2, s.height() / 2), s), pm, QRectF(pm.rect()));
            p->setClipping(false);
        }
        if (hover || sel) {
            p->setPen(QPen(sel ? theme::accent : QColor(0x5A, 0x5C, 0x63), sel ? 2 : 1.5));
            p->setBrush(Qt::NoBrush);
            p->drawRoundedRect(QRectF(tile).adjusted(0.5, 0.5, -0.5, -0.5), 8, 8);
        }
        if (idx.data(FavRole).toBool())
            p->drawPixmap(QRect(tile.right() - 22, tile.top() + 6, 16, 16), niconPixmap("star", 16, theme::accent));
        QFont f = opt.font;
        f.setPixelSize(11);
        p->setFont(f);
        p->setPen(sel ? theme::text : theme::muted);
        const QRect tr(opt.rect.left() + 4, tile.bottom() + 4, opt.rect.width() - 8, 16);
        p->drawText(tr, Qt::AlignHCenter | Qt::AlignVCenter, p->fontMetrics().elidedText(idx.data(Qt::DisplayRole).toString(), Qt::ElideRight, tr.width()));
        p->restore();
    }
};

QString kindTitle(const QString& k) {
    if (k == "text") return QStringLiteral("Chữ decor");
    if (k == "decor") return QStringLiteral("Decor");
    if (k == "favorites") return QStringLiteral("Yêu thích");
    return QStringLiteral("Bố cục mẫu");
}
}  // namespace

QStringList TemplateBrowser::styleOrder() {
    return {QStringLiteral("Hàn Quốc"), QStringLiteral("Trung Quốc"), QStringLiteral("Việt Nam"), QStringLiteral("Tạp chí"),
            QStringLiteral("Viết tay"), QStringLiteral("Tối giản"), QStringLiteral("Phóng sự"), QStringLiteral("Nghi lễ")};
}

QString TemplateBrowser::thumbKey(const Template& t) {
    const QByteArray json = QJsonDocument(templateToJson(t)).toJson(QJsonDocument::Compact);
    return t.id + "-" + QCryptographicHash::hash(json, QCryptographicHash::Md5).toHex().left(12);
}

TemplateBrowser::TemplateBrowser(TemplateLibrary* lib, ImageProvider* prov, QWidget* parent) : QWidget(parent), m_lib(lib), m_prov(prov) {
    setObjectName("panel");
    setAttribute(Qt::WA_StyledBackground);
    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(12, 12, 8, 8);
    lay->setSpacing(8);
    m_title = new QLabel;
    m_title->setObjectName("title");
    lay->addWidget(m_title);
    m_search = new QLineEdit;
    m_search->setObjectName("search");
    m_search->setClearButtonEnabled(true);
    m_search->addAction(nicon("search"), QLineEdit::LeadingPosition);
    m_search->setPlaceholderText(QStringLiteral("Tìm: hàn, poster, glow house, 3 ảnh…"));
    lay->addWidget(m_search);
    m_chips = new QWidget;
    m_chipLay = new FlowLayout(m_chips, 5);
    lay->addWidget(m_chips);
    m_count = new QComboBox;
    m_count->addItem(QStringLiteral("Mọi số ảnh"), 0);
    for (int i = 1; i <= 9; ++i) m_count->addItem(QStringLiteral("%1 ảnh").arg(i), i);
    lay->addWidget(m_count);
    m_stack = new QStackedWidget;
    for (const QString kind : {"text", "collage", "social", "album", "user", "decor", "favorites"}) m_stack->addWidget(makeList(kind));
    lay->addWidget(m_stack, 1);
    auto* hint = new QLabel(QStringLiteral("Nhấp đúp để dùng · kéo mẫu chữ thả lên ảnh · chuột phải để thêm vào Yêu thích"));
    hint->setWordWrap(true);
    hint->setObjectName("muted");
    hint->setStyleSheet("font-size: 11px;");
    lay->addWidget(hint);

    m_timer = new QTimer(this);
    m_timer->setInterval(0);
    connect(m_timer, &QTimer::timeout, this, &TemplateBrowser::pumpThumbs);
    m_hover = new QTimer(this);
    m_hover->setSingleShot(true);
    m_hover->setInterval(280);
    connect(m_hover, &QTimer::timeout, this, [this] { if (!m_hoverId.isEmpty()) emit previewRequested(m_hoverId); });
    m_searchDelay = new QTimer(this);
    m_searchDelay->setSingleShot(true);
    m_searchDelay->setInterval(160);
    connect(m_searchDelay, &QTimer::timeout, this, &TemplateBrowser::fill);
    connect(m_search, &QLineEdit::textChanged, m_searchDelay, qOverload<>(&QTimer::start));
    connect(m_count, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] { setImageCountFilter(m_count->currentData().toInt()); });
    showKind("text");
    fill();
}

QListWidget* TemplateBrowser::makeList(const QString& kind) {
    auto* l = new TemplateList(kind == "text" || kind == "favorites");
    l->setObjectName("list-" + kind);
    l->setItemDelegate(new TileDelegate(l));
    l->viewport()->installEventFilter(this);
    m_lists.insert(kind, l);
    connect(l, &QListWidget::itemActivated, this, &TemplateBrowser::activate);
    connect(l, &QListWidget::itemDoubleClicked, this, &TemplateBrowser::activate);
    connect(l, &QListWidget::itemEntered, this, [this, kind](QListWidgetItem* it) {
        if (kind == "decor") return;
        m_hoverId = it->data(IdRole).toString();
        m_hover->start();
    });
    connect(l, &QListWidget::customContextMenuRequested, this, [this, l, kind](QPoint pos) {
        QListWidgetItem* it = l->itemAt(pos);
        if (!it || kind == "decor") return;
        const QString id = it->data(IdRole).toString();
        QMenu m(this);
        m.addAction(nicon("check"), QStringLiteral("Dùng mẫu này"), this, [this, it] { activate(it); });
        m.addAction(nicon("star"), isFavorite(id) ? QStringLiteral("Bỏ khỏi Yêu thích") : QStringLiteral("Thêm vào Yêu thích"), this, [this, id] { toggleFavorite(id); });
        m.exec(l->viewport()->mapToGlobal(pos));
    });
    return l;
}

void TemplateBrowser::activate(QListWidgetItem* it) {
    if (!it) return;
    const QString id = it->data(IdRole).toString();
    if (it->listWidget() == m_lists.value("decor")) {
        emit insertDecoration(id);
        return;
    }
    m_hover->stop();
    emit previewCleared();
    const Template* t = m_lib->byId(id);
    if (t && t->kind == "text") emit insertTextDecor(id);
    else if (t) emit applyTemplate(id);
}

bool TemplateBrowser::eventFilter(QObject* o, QEvent* e) {
    if (e->type() == QEvent::Leave) {
        for (auto* l : std::as_const(m_lists))
            if (o == l->viewport()) {
                m_hover->stop();
                m_hoverId.clear();
                emit previewCleared();
            }
    }
    return QWidget::eventFilter(o, e);
}

void TemplateBrowser::reload() { fill(); }

void TemplateBrowser::setImageCountFilter(int c) {
    m_filter = c;
    const int idx = m_count->findData(c);
    if (idx >= 0 && idx != m_count->currentIndex()) {
        const QSignalBlocker b(m_count);
        m_count->setCurrentIndex(idx);
    }
    fill();
}

void TemplateBrowser::setStyleFilter(const QString& s) {
    m_style = s;
    updateChips();
    fill();
}

void TemplateBrowser::showKind(const QString& kind) {
    if (!m_lists.contains(kind)) return;
    m_kind = kind;
    m_stack->setCurrentWidget(m_lists.value(kind));
    m_title->setText(kindTitle(kind));
    updateChips();
    // thumbnails of the visible list first
    QQueue<QListWidgetItem*> front, back;
    for (auto* it : std::as_const(m_pending)) (it->listWidget() == m_lists.value(kind) ? front : back).enqueue(it);
    m_pending.clear();
    for (auto* it : std::as_const(front)) m_pending.enqueue(it);
    for (auto* it : std::as_const(back)) m_pending.enqueue(it);
}

void TemplateBrowser::updateChips() {
    while (QLayoutItem* it = m_chipLay->takeAt(0)) {
        delete it->widget();
        delete it;
    }
    auto chip = [this](const QString& label, bool checked, auto fn) {
        auto* b = new QToolButton;
        b->setText(label);
        b->setCheckable(true);
        b->setChecked(checked);
        b->setStyleSheet(QStringLiteral("QToolButton { border: 1px solid %1; border-radius: 12px; padding: 3px 9px; font-size: 11px; }"
                                        "QToolButton:checked { background: %2; color: #1A1205; border-color: %2; }")
                             .arg(theme::border.name(), theme::accent.name()));
        connect(b, &QToolButton::clicked, this, fn);
        m_chipLay->addWidget(b);
    };
    const bool layouts = m_kind == "collage" || m_kind == "social" || m_kind == "album" || m_kind == "user";
    m_count->setVisible(layouts);
    m_chips->setVisible(m_kind == "text" || layouts);
    if (m_kind == "text") {
        // two rows would be nicer; a scrolling row keeps the panel compact
        chip(QStringLiteral("Tất cả"), m_style.isEmpty(), [this] { setStyleFilter({}); });
        for (const QString& s : styleOrder()) chip(s, m_style == s, [this, s] { setStyleFilter(s); });
    } else if (layouts) {
        const QList<QPair<QString, QString>> kinds{{"collage", QStringLiteral("Ghép ảnh")}, {"social", QStringLiteral("Mạng XH")},
                                                   {"album", QStringLiteral("Album")}, {"user", QStringLiteral("Của tôi")}};
        for (const auto& [k, label] : kinds) chip(label, m_kind == k, [this, k = k] { showKind(k); });
    }
}

bool TemplateBrowser::isFavorite(const QString& id) const { return QSettings().value("favoriteTemplates").toStringList().contains(id); }

void TemplateBrowser::toggleFavorite(const QString& id) {
    QStringList f = QSettings().value("favoriteTemplates").toStringList();
    if (f.contains(id)) f.removeAll(id);
    else f.prepend(id);
    QSettings().setValue("favoriteTemplates", f);
    fill();
}

QStringList TemplateBrowser::itemIds(const QString& kind) const {
    QStringList out;
    if (auto* l = m_lists.value(kind))
        for (int i = 0; i < l->count(); ++i) out << l->item(i)->data(IdRole).toString();
    return out;
}

int TemplateBrowser::tabCount(const QString& kind) const {
    auto* l = m_lists.value(kind);
    return l ? l->count() : 0;
}

void TemplateBrowser::setDocumentShape(double aspect, bool spread) {
    m_aspect = aspect;
    m_spread = spread;
    fill();
}

bool TemplateBrowser::matches(const Template& t) const {
    const QString q = m_search->text().trimmed();
    if (q.isEmpty()) return true;
    QString hay = t.name + " " + t.tags.join(' ');
    for (const auto& x : t.texts) hay += " " + x.text;
    if (t.imageCount > 0) hay += QStringLiteral(" %1 ảnh").arg(t.imageCount);
    for (const QString& w : q.split(' ', Qt::SkipEmptyParts))
        if (!hay.contains(w, Qt::CaseInsensitive)) {
            // a two-word query like "glow house" should match as a phrase too
            if (!hay.contains(q, Qt::CaseInsensitive)) return false;
        }
    return true;
}

void TemplateBrowser::fill() {
    m_pending.clear();
    for (auto it = m_lists.begin(); it != m_lists.end(); ++it) it.value()->clear();
    static const QIcon placeholderIcon = [] {
        QPixmap pm(kIcon, kIcon);
        pm.fill(QColor(0x2A, 0x2B, 0x30));
        return QIcon(pm);
    }();
    const QStringList favs = QSettings().value("favoriteTemplates").toStringList();
    auto add = [&](QListWidget* l, const Template* t) {
        auto* item = new QListWidgetItem(placeholderIcon, t->name);
        item->setData(IdRole, t->id);
        item->setData(FavRole, favs.contains(t->id));
        item->setToolTip(t->name + "\n" + t->tags.join(", "));
        l->addItem(item);
        m_pending.enqueue(item);
    };
    for (const QString kind : {"text", "collage", "social", "album"}) {
        const bool shaped = m_aspect > 0 && kind != "text";
        auto list = m_lib->query(kind, {}, shaped ? std::optional<double>(m_aspect) : std::nullopt);
        if (shaped && kind == "album") {
            double best = 1e9;
            for (const Template* t : list)
                if (t->spread == m_spread) best = std::min(best, std::abs(std::log(t->aspect / m_aspect)));
            decltype(list) keep;
            for (const Template* t : list)
                if (t->userMade || (t->spread == m_spread && std::abs(std::log(t->aspect / m_aspect)) <= best + 0.02)) keep << t;
            list = keep;
        }
        if (kind == "text") {
            const QStringList order = styleOrder();
            auto rank = [&](const Template* t) {
                for (int i = 0; i < order.size(); ++i) if (t->tags.contains(order[i])) return i;
                return int(order.size());
            };
            std::stable_sort(list.begin(), list.end(), [&](const Template* a, const Template* b) { return rank(a) < rank(b); });
            decltype(list) mixed;  // inside each style, alternate the compositions
            for (int i = 0; i < list.size();) {
                int j = i;
                while (j < list.size() && rank(list[j]) == rank(list[i])) ++j;
                mixed += interleaveByLayout(list.mid(i, j - i));
                i = j;
            }
            list = mixed;
        }
        for (const Template* t : list) {
            if (m_filter > 0 && kind != "text" && t->imageCount != m_filter) continue;
            if (kind == "text" && !m_style.isEmpty() && !t->tags.contains(m_style)) continue;
            if (!matches(*t)) continue;
            add(m_lists.value(t->userMade ? "user" : kind), t);
        }
    }
    for (const QString& id : favs)
        if (const Template* t = m_lib->byId(id); t && matches(*t)) add(m_lists.value("favorites"), t);
    // ornaments
    QFile idx(assetsDir() + "/decorations/index.json");
    if (idx.open(QIODevice::ReadOnly)) {
        const QString q = m_search->text().trimmed();
        for (const auto& v : QJsonDocument::fromJson(idx.readAll()).array()) {
            const QJsonObject o = v.toObject();
            const QString id = o["id"].toString();
            if (!q.isEmpty() && !id.contains(q, Qt::CaseInsensitive) && !o["group"].toString().contains(q, Qt::CaseInsensitive)) continue;
            QPixmap pm(kIcon, kIcon);
            pm.fill(Qt::transparent);
            QFile f(assetsDir() + "/decorations/" + id + ".svg");
            if (f.open(QIODevice::ReadOnly)) {
                QByteArray svg = f.readAll();
                svg.replace("currentColor", "#E8E8EA").replace("#000000", "#E8E8EA").replace("black", "#E8E8EA");
                QSvgRenderer r(svg);
                QPainter p(&pm);
                p.setRenderHint(QPainter::Antialiasing);
                const QSizeF s = QSizeF(r.defaultSize()).scaled(QSizeF(kIcon * 0.7, kIcon * 0.7), Qt::KeepAspectRatio);
                r.render(&p, QRectF(QPointF(kIcon / 2.0 - s.width() / 2, kIcon / 2.0 - s.height() / 2), s));
            }
            auto* item = new QListWidgetItem(QIcon(pm), o["group"].toString());
            item->setData(IdRole, id);
            m_lists.value("decor")->addItem(item);
        }
    }
    // visible list first
    QQueue<QListWidgetItem*> front, back;
    for (auto* it : std::as_const(m_pending)) (it->listWidget() == m_lists.value(m_kind) ? front : back).enqueue(it);
    m_pending.clear();
    for (auto* it : std::as_const(front)) m_pending.enqueue(it);
    for (auto* it : std::as_const(back)) m_pending.enqueue(it);
    m_timer->start();
}

void TemplateBrowser::pumpThumbs() {
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/thumbs";
    QDir().mkpath(dir);
    for (int n = 0; n < 3 && !m_pending.isEmpty(); ++n) {
        QListWidgetItem* item = m_pending.dequeue();
        const Template* t = m_lib->byId(item->data(IdRole).toString());
        if (!t) continue;
        const QString path = dir + "/" + thumbKey(*t) + ".png";
        QImage img;
        if (QFileInfo::exists(path)) img.load(path);
        if (img.isNull()) {
            img = renderTemplateThumb(*t, QSize(320, 320), *m_prov, QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/placeholders");
            img.save(path);
        }
        item->setIcon(QIcon(QPixmap::fromImage(img)));
    }
    if (m_pending.isEmpty()) m_timer->stop();
}

}  // namespace ni
