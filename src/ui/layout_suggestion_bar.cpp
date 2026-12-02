#include "layout_suggestion_bar.h"
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPainter>
#include <QPointer>
#include <QVBoxLayout>
#include "album_planner.h"
#include "image_source.h"
#include "renderer.h"
#include "theme.h"

namespace ni {

namespace {
constexpr int kIdRole = Qt::UserRole + 1;
const QSize kIcon(150, 92);
}

LayoutSuggestionBar::LayoutSuggestionBar(const TemplateLibrary* lib, ImageProvider* prov, QWidget* parent)
    : QWidget(parent), m_lib(lib), m_prov(prov) {
    setObjectName("suggestionBar");
    setAttribute(Qt::WA_StyledBackground);
    setStyleSheet(QStringLiteral("#suggestionBar{background:%1;border-top:1px solid %2;}").arg(theme::bg1.name(), theme::border.name()));
    m_pool.setMaxThreadCount(2);
    auto* v = new QVBoxLayout(this);
    v->setContentsMargins(14, 8, 14, 8);
    v->setSpacing(6);
    auto* head = new QHBoxLayout;
    auto* icon = new QLabel;
    icon->setPixmap(niconPixmap("sparkles", 14, theme::accent));
    head->addWidget(icon);
    m_title = new QLabel;
    m_title->setObjectName("sectionTitle");
    m_title->setStyleSheet("padding:0;");
    head->addWidget(m_title);
    head->addStretch(1);
    auto* hint = new QLabel(QStringLiteral("Rê chuột để xem thử trên trang · bấm để áp dụng"));
    hint->setObjectName("muted");
    hint->setStyleSheet("font-size:11px;");
    head->addWidget(hint);
    v->addLayout(head);
    m_list = new QListWidget;
    m_list->setObjectName("suggestionList");
    m_list->setViewMode(QListView::IconMode);
    m_list->setFlow(QListView::LeftToRight);
    m_list->setWrapping(false);
    m_list->setMovement(QListView::Static);
    m_list->setIconSize(kIcon);
    m_list->setGridSize(kIcon + QSize(14, 10));
    m_list->setFixedHeight(kIcon.height() + 26);
    m_list->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_list->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setMouseTracking(true);
    m_list->setFrameShape(QFrame::NoFrame);
    m_list->setStyleSheet("QListWidget{background:transparent;} QListWidget::item{border-radius:6px;padding:2px;}"
                          "QListWidget::item:hover{background:#33302B;}");
    m_list->viewport()->installEventFilter(this);
    v->addWidget(m_list);
    connect(m_list, &QListWidget::itemEntered, this, [this](QListWidgetItem* it) { emit hovered(it->data(kIdRole).toString()); });
    connect(m_list, &QListWidget::itemClicked, this, [this](QListWidgetItem* it) { emit activated(it->data(kIdRole).toString()); });
    hide();
}

LayoutSuggestionBar::~LayoutSuggestionBar() { stop(); }

void LayoutSuggestionBar::stop() {
    ++m_generation;
    m_pool.clear();
    m_pool.waitForDone();
}

bool LayoutSuggestionBar::eventFilter(QObject* o, QEvent* e) {
    if (o == m_list->viewport() && e->type() == QEvent::Leave) emit left();
    return QWidget::eventFilter(o, e);
}

int LayoutSuggestionBar::count() const { return m_list->count(); }

QString LayoutSuggestionBar::idAt(int row) const {
    const QListWidgetItem* it = m_list->item(row);
    return it ? it->data(kIdRole).toString() : QString();
}

void LayoutSuggestionBar::setPage(const Document& doc, int page) {
    if (doc.settings.kind == DocKind::PhotoDecor || page < 0 || page >= doc.pages.size()) {
        m_list->clear();
        m_key.clear();
        hide();
        return;
    }
    QStringList imgs;
    QVector<bool> portraits;
    for (const auto& e : doc.pages[page].elements)
        if (auto* im = std::get_if<ImageElement>(&e.data); im && !im->path.isEmpty()) {
            imgs << im->path;
            const ImageInfo inf = m_prov->info(im->path);
            portraits << inf.portrait();
        }
    const QString key = doc.pages[page].id + "|" + imgs.join('|') + "|" + QString::number(doc.settings.pageSizeMm.width());
    if (key == m_key) return;  // same photos: keep the list (layout changes don't need new suggestions)
    m_key = key;
    const int gen = ++m_generation;
    m_rendered = 0;
    m_list->clear();
    const auto list = m_lib ? suggestLayouts(*m_lib, doc, page, portraits, 14) : QVector<const Template*>{};
    setVisible(!list.isEmpty());
    m_title->setText(QStringLiteral("GỢI Ý BỐ CỤC · %1 ẢNH").arg(imgs.size()));
    QPixmap blank(kIcon);
    blank.fill(theme::bg2);
    QPointer<LayoutSuggestionBar> self(this);
    for (int i = 0; i < list.size(); ++i) {
        auto* it = new QListWidgetItem(QIcon(blank), QString());
        it->setData(kIdRole, list[i]->id);
        it->setToolTip(list[i]->name);
        m_list->addItem(it);
        const Template tpl = *list[i];
        Document temp;
        temp.settings = doc.settings;
        temp.couple = doc.couple;
        Page p;
        p.id = newId();
        p.background = doc.pages[page].background;
        temp.pages << p;
        ImageProvider* prov = m_prov;
        m_pool.start([self, temp, tpl, imgs, prov, i, gen]() mutable {
            if (!self || self->m_generation != gen) return;
            applyTemplate(temp.pages[0], temp.settings, tpl, imgs, *prov, nullptr);
            RenderOptions o;
            o.preview = true;
            o.includeBleed = false;
            o.drawLogo = false;
            o.proxyMaxEdge = 256;
            o.dpi = std::max(8, int(kIcon.width() * 1.5 / (temp.canvasSizeMm().width() / 25.4)));
            const QImage img = renderPage(temp, 0, *prov, o);
            QMetaObject::invokeMethod(self, [self, img, i, gen] {
                if (!self || self->m_generation != gen || i >= self->m_list->count()) return;
                QPixmap pm(kIcon);
                pm.fill(Qt::transparent);
                const QImage scaled = img.scaled(kIcon, Qt::KeepAspectRatio, Qt::SmoothTransformation);
                {
                    QPainter painter(&pm);
                    painter.drawImage(QPointF((kIcon.width() - scaled.width()) / 2.0, (kIcon.height() - scaled.height()) / 2.0), scaled);
                }
                self->m_list->item(i)->setIcon(QIcon(pm));
                ++self->m_rendered;
            }, Qt::QueuedConnection);
        });
    }
}

}  // namespace ni
