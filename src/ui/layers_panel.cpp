#include "layers_panel.h"
#include <QAbstractItemModel>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QRegularExpression>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include "document_model.h"
#include "theme.h"

namespace ni {

namespace {
constexpr int kIdRole = Qt::UserRole + 1;

QToolButton* rowButton(const QString& icon, const QString& tip, const QString& name) {
    auto* b = new QToolButton;
    b->setObjectName(name);
    b->setIcon(nicon(icon));
    b->setIconSize(QSize(15, 15));
    b->setToolTip(tip);
    b->setAutoRaise(true);
    b->setFixedSize(26, 26);
    return b;
}
}  // namespace

LayersPanel::LayersPanel(QWidget* parent) : QWidget(parent) {
    auto* v = new QVBoxLayout(this);
    v->setContentsMargins(14, 14, 14, 14);
    v->setSpacing(8);
    auto* title = new QLabel(QStringLiteral("Lớp"));
    title->setObjectName("title");
    v->addWidget(title);
    auto* hint = new QLabel(QStringLiteral("Kéo để đổi thứ tự · nhấp đúp để đổi tên"));
    hint->setObjectName("muted");
    v->addWidget(hint);
    m_list = new QListWidget;
    m_list->setObjectName("layerList");
    m_list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_list->setDragDropMode(QAbstractItemView::InternalMove);
    m_list->setDefaultDropAction(Qt::MoveAction);
    m_list->setSpacing(1);
    v->addWidget(m_list, 1);

    connect(m_list, &QListWidget::itemSelectionChanged, this, [this] {
        if (m_syncing) return;
        QStringList ids;
        for (int r = m_list->count() - 1; r >= 0; --r)  // bottom → top, the canvas order
            if (m_list->item(r)->isSelected()) ids << idAt(r);
        m_selection = ids;
        emit selectionRequested(ids);
    });
    connect(m_list, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem* it) { startRename(m_list->row(it)); });
    connect(m_list->model(), &QAbstractItemModel::rowsMoved, this, [this](const QModelIndex&, int start, int, const QModelIndex&, int row) {
        const int to = row > start ? row - 1 : row;
        // The list already shows the new order; apply it to the document once the drop has finished.
        const QString id = m_list->item(to) ? m_list->item(to)->data(kIdRole).toString() : QString();
        QTimer::singleShot(0, this, [this, id, to] {
            if (!m_model || id.isEmpty()) return;
            const int n = m_model->doc().pages[m_page].elements.size();
            moveToIndex(*m_model, m_page, id, n - 1 - to);
        });
    });
}

void LayersPanel::setModel(DocumentModel* m) {
    if (m_model) disconnect(m_model, nullptr, this, nullptr);
    m_model = m;
    m_selection.clear();
    if (m_model) {
        connect(m_model, &DocumentModel::pageChanged, this, [this](int p) { if (p == m_page) rebuild(); });
        connect(m_model, &DocumentModel::documentChanged, this, &LayersPanel::rebuild);
    }
    rebuild();
}

void LayersPanel::setPage(int page) {
    m_page = page;
    m_selection.clear();
    rebuild();
}

QString LayersPanel::idAt(int row) const {
    const QListWidgetItem* it = m_list->item(row);
    return it ? it->data(kIdRole).toString() : QString();
}

QString LayersPanel::labelAt(int row) const {
    const QListWidgetItem* it = m_list->item(row);
    if (!it) return {};
    const auto* e = m_list->itemWidget(const_cast<QListWidgetItem*>(it))->findChild<QLineEdit*>();
    return e ? e->text() : QString();
}

void LayersPanel::moveRow(int from, int to) {
    if (!m_model) return;
    const QString id = idAt(from);
    if (id.isEmpty()) return;
    const int n = m_model->doc().pages[m_page].elements.size();
    moveToIndex(*m_model, m_page, id, n - 1 - to);
}

void LayersPanel::setSelection(const QStringList& ids) {
    m_selection = ids;
    m_syncing = true;
    for (int r = 0; r < m_list->count(); ++r) m_list->item(r)->setSelected(ids.contains(idAt(r)));
    m_syncing = false;
}

void LayersPanel::startRename(int row) {
    QListWidgetItem* it = m_list->item(row);
    if (!it) return;
    auto* e = m_list->itemWidget(it)->findChild<QLineEdit*>();
    e->setAttribute(Qt::WA_TransparentForMouseEvents, false);
    e->setReadOnly(false);
    e->setFocusPolicy(Qt::StrongFocus);
    e->setFocus();
    e->selectAll();
}

void LayersPanel::rebuild() {
    m_syncing = true;
    for (int r = 0; r < m_list->count(); ++r)
        if (QWidget* w = m_list->itemWidget(m_list->item(r))) w->setObjectName({}), w->hide();
    for (QWidget* w : m_list->findChildren<QWidget*>(QRegularExpression("^(eye|lock|name)_"))) w->setObjectName({});
    m_list->clear();
    m_syncing = false;
    if (!m_model || m_page >= m_model->doc().pages.size()) return;
    const auto& els = m_model->doc().pages[m_page].elements;
    for (int z = els.size() - 1; z >= 0; --z) {
        const Element& el = els[z];
        auto* it = new QListWidgetItem;
        it->setData(kIdRole, el.id);
        it->setSizeHint(QSize(0, 38));
        m_list->addItem(it);

        auto* row = new QWidget;
        auto* h = new QHBoxLayout(row);
        h->setContentsMargins(el.groupId.isEmpty() ? 6 : 22, 0, 4, 0);
        h->setSpacing(6);
        auto* kind = new QLabel;
        const char* icon = el.kind == ElementKind::Text ? "type" : el.kind == ElementKind::Image ? "image" : "sparkles";
        kind->setPixmap(niconPixmap(icon, 16, el.hidden ? theme::muted : theme::text));
        kind->setAttribute(Qt::WA_TransparentForMouseEvents);
        h->addWidget(kind);
        auto* name = new QLineEdit(layerLabel(el));
        name->setObjectName("name_" + el.id);
        name->setFrame(false);
        name->setReadOnly(true);
        name->setFocusPolicy(Qt::NoFocus);
        name->setAttribute(Qt::WA_TransparentForMouseEvents);
        name->setStyleSheet(QStringLiteral("QLineEdit{background:transparent;border:none;padding:0;color:%1;} QLineEdit:!read-only{background:%2;border-radius:4px;padding:2px 4px;}")
                                .arg((el.hidden ? theme::muted : theme::text).name(), theme::bg2.name()));
        h->addWidget(name, 1);
        const QString id = el.id;
        connect(name, &QLineEdit::editingFinished, this, [this, name, id] {
            if (!m_model) return;
            name->setReadOnly(true);
            name->setFocusPolicy(Qt::NoFocus);
            name->setAttribute(Qt::WA_TransparentForMouseEvents);
            for (const auto& e : m_model->doc().pages[m_page].elements)
                if (e.id == id && name->text() != layerLabel(e)) {
                    renameElement(*m_model, m_page, id, name->text());  // rebuilds; old row widgets are deleted later
                    return;
                }
        });
        auto* eye = rowButton(el.hidden ? "eye-off" : "eye", el.hidden ? QStringLiteral("Hiện") : QStringLiteral("Ẩn"), "eye_" + el.id);
        connect(eye, &QToolButton::clicked, this, [this, id] {
            for (const auto& e : m_model->doc().pages[m_page].elements)
                if (e.id == id) return ni::setHidden(*m_model, m_page, {id}, !e.hidden);
        });
        h->addWidget(eye);
        auto* lock = rowButton(el.locked ? "lock" : "lock-open", el.locked ? QStringLiteral("Mở khóa") : QStringLiteral("Khóa"), "lock_" + el.id);
        if (!el.locked) lock->setStyleSheet("QToolButton{opacity:0.5}");
        connect(lock, &QToolButton::clicked, this, [this, id] {
            for (const auto& e : m_model->doc().pages[m_page].elements)
                if (e.id == id) return ni::setLocked(*m_model, m_page, {id}, !e.locked);
        });
        h->addWidget(lock);
        m_list->setItemWidget(it, row);
    }
    setSelection(m_selection);
}

}  // namespace ni
