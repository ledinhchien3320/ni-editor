#include "template_browser.h"
#include <QComboBox>
#include <QCoreApplication>
#include <QDir>
#include <QDrag>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMimeData>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <cmath>

namespace ni {

namespace {
class TemplateList : public QListWidget {
public:
    explicit TemplateList(bool draggable) {
        setViewMode(QListView::IconMode);
        setResizeMode(QListView::Adjust);
        setMovement(QListView::Static);
        setIconSize(QSize(150, 150));
        setGridSize(QSize(166, 176));
        setWordWrap(true);
        setUniformItemSizes(true);
        setDragEnabled(draggable);
        setSelectionMode(QAbstractItemView::SingleSelection);
    }

protected:
    QMimeData* mimeData(const QList<QListWidgetItem*>& items) const override {
        auto* m = new QMimeData;
        if (!items.isEmpty()) m->setData(TemplateBrowser::kMime, items.first()->data(Qt::UserRole).toString().toUtf8());
        return m;
    }
    QStringList mimeTypes() const override { return {TemplateBrowser::kMime}; }
};

QString kindLabel(const QString& k) {
    if (k == "text") return QStringLiteral("Chữ decor");
    if (k == "collage") return QStringLiteral("Ghép ảnh");
    if (k == "social") return QStringLiteral("Mạng xã hội");
    if (k == "album") return QStringLiteral("Album");
    return QStringLiteral("Mẫu của tôi");
}
}  // namespace

TemplateBrowser::TemplateBrowser(TemplateLibrary* lib, ImageProvider* prov, QWidget* parent)
    : QWidget(parent), m_lib(lib), m_prov(prov) {
    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(4, 4, 4, 4);
    auto* row = new QHBoxLayout;
    row->addWidget(new QLabel(QStringLiteral("Số ảnh:")));
    m_count = new QComboBox;
    m_count->addItem(QStringLiteral("Tất cả"), 0);
    for (int i = 1; i <= 9; ++i) m_count->addItem(QString::number(i), i);
    row->addWidget(m_count, 1);
    lay->addLayout(row);
    m_tabs = new QTabWidget;
    m_tabs->setDocumentMode(true);
    for (const QString kind : {"text", "collage", "social", "album", "user"}) {
        auto* l = new TemplateList(kind == "text");
        l->setObjectName("list-" + QString(kind));
        m_lists.insert(kind, l);
        m_tabs->addTab(l, kindLabel(kind));
        connect(l, &QListWidget::itemActivated, this, [this, kind](QListWidgetItem* it) {
            const QString id = it->data(Qt::UserRole).toString();
            const Template* t = m_lib->byId(id);
            if (t && t->kind == "text") emit insertTextDecor(id);
            else emit applyTemplate(id);
        });
    }
    lay->addWidget(m_tabs, 1);
    auto* hint = new QLabel(QStringLiteral("Nhấp đúp để áp dụng. Kéo mẫu chữ thả vào trang."));
    hint->setWordWrap(true);
    hint->setStyleSheet("color: gray; font-size: 11px;");
    lay->addWidget(hint);
    m_timer = new QTimer(this);
    m_timer->setInterval(0);
    connect(m_timer, &QTimer::timeout, this, &TemplateBrowser::pumpThumbs);
    connect(m_tabs, &QTabWidget::currentChanged, this, [this] {
        // generate thumbnails of the newly visible tab first
        auto* l = qobject_cast<QListWidget*>(m_tabs->currentWidget());
        if (!l) return;
        QQueue<QListWidgetItem*> front, back;
        for (auto* it : std::as_const(m_pending)) (it->listWidget() == l ? front : back).enqueue(it);
        m_pending.clear();
        for (auto* it : std::as_const(front)) m_pending.enqueue(it);
        for (auto* it : std::as_const(back)) m_pending.enqueue(it);
    });
    connect(m_count, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] { setImageCountFilter(m_count->currentData().toInt()); });
    fill();
}

void TemplateBrowser::reload() { fill(); }

void TemplateBrowser::setImageCountFilter(int c) {
    m_filter = c;
    const int idx = m_count->findData(c);
    if (idx >= 0 && idx != m_count->currentIndex()) {
        QSignalBlocker b(m_count);
        m_count->setCurrentIndex(idx);
    }
    fill();
}

void TemplateBrowser::showKind(const QString& kind) {
    if (auto* l = m_lists.value(kind)) m_tabs->setCurrentWidget(l);
}

void TemplateBrowser::setDocumentShape(double aspect, bool spread) {
    m_aspect = aspect;
    m_spread = spread;
    fill();
}

QStringList TemplateBrowser::itemIds(const QString& kind) const {
    QStringList out;
    if (auto* l = m_lists.value(kind))
        for (int i = 0; i < l->count(); ++i) out << l->item(i)->data(Qt::UserRole).toString();
    return out;
}

int TemplateBrowser::tabCount(const QString& kind) const {
    auto* l = m_lists.value(kind);
    return l ? l->count() : 0;
}

QString TemplateBrowser::thumbPath(const Template& t) const {
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/thumbs-" + QCoreApplication::applicationVersion();
    QDir().mkpath(dir);
    return dir + "/" + t.id + ".png";
}

void TemplateBrowser::fill() {
    m_pending.clear();
    for (auto it = m_lists.begin(); it != m_lists.end(); ++it) it.value()->clear();
    QVector<QListWidgetItem*> visibleFirst, rest;
    QListWidget* visible = qobject_cast<QListWidget*>(m_tabs->currentWidget());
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
        for (const Template* t : list) {
            if (m_filter > 0 && kind != "text" && t->imageCount != m_filter) continue;
            QListWidget* l = m_lists.value(t->userMade ? "user" : kind);
            static const QIcon placeholderIcon = [] {
                QPixmap pm(150, 150);
                pm.fill(QColor(238, 235, 231));
                return QIcon(pm);
            }();
            auto* item = new QListWidgetItem(placeholderIcon, t->name);
            item->setData(Qt::UserRole, t->id);
            item->setToolTip(t->name + "\n" + t->tags.join(", "));
            l->addItem(item);
            (l == visible ? visibleFirst : rest) << item;
        }
    }
    for (auto* it : visibleFirst) m_pending.enqueue(it);
    for (auto* it : rest) m_pending.enqueue(it);
    m_timer->start();
}

void TemplateBrowser::pumpThumbs() {
    for (int n = 0; n < 3 && !m_pending.isEmpty(); ++n) {
        QListWidgetItem* item = m_pending.dequeue();
        const Template* t = m_lib->byId(item->data(Qt::UserRole).toString());
        if (!t) continue;
        const QString path = thumbPath(*t);
        QImage img;
        if (!t->userMade && QFileInfo::exists(path)) img.load(path);
        if (img.isNull()) {
            img = renderTemplateThumb(*t, QSize(300, 300), *m_prov,
                                      QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/placeholders");
            img.save(path);
        }
        item->setIcon(QIcon(QPixmap::fromImage(img)));
    }
    if (m_pending.isEmpty()) m_timer->stop();
}

}  // namespace ni
