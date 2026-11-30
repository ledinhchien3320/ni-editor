#include "page_strip.h"
#include <QHBoxLayout>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSet>
#include <QTimer>
#include <QVBoxLayout>
#include "document_json.h"
#include "renderer.h"

namespace ni {

PageStrip::PageStrip(DocumentModel* model, ImageProvider* prov, QWidget* parent) : QWidget(parent), m_prov(prov) {
    auto* lay = new QHBoxLayout(this);
    lay->setContentsMargins(4, 2, 4, 2);
    m_list = new QListWidget;
    m_list->setViewMode(QListView::IconMode);
    m_list->setFlow(QListView::LeftToRight);
    m_list->setWrapping(false);
    m_list->setIconSize(QSize(180, 90));
    m_list->setFixedHeight(130);
    m_list->setDragDropMode(QAbstractItemView::InternalMove);
    m_list->setMovement(QListView::Snap);
    lay->addWidget(m_list, 1);
    auto* col = new QVBoxLayout;
    auto* add = new QPushButton(QStringLiteral("+ Thêm trang"));
    auto* dup = new QPushButton(QStringLiteral("Nhân bản"));
    auto* del = new QPushButton(QStringLiteral("Xóa trang"));
    col->addWidget(add);
    col->addWidget(dup);
    col->addWidget(del);
    lay->addLayout(col);
    m_debounce = new QTimer(this);
    m_debounce->setSingleShot(true);
    m_debounce->setInterval(400);
    connect(m_debounce, &QTimer::timeout, this, [this] {
        for (int p : std::as_const(m_dirty)) refreshThumb(p);
        m_dirty.clear();
    });
    connect(add, &QPushButton::clicked, this, &PageStrip::addPage);
    connect(dup, &QPushButton::clicked, this, [this] { duplicatePage(m_list->currentRow()); });
    connect(del, &QPushButton::clicked, this, [this] {
        if (pageCount() <= 1) return;
        if (QMessageBox::question(this, QStringLiteral("Xóa trang"), QStringLiteral("Xóa trang này? Có thể hoàn tác bằng Ctrl+Z.")) == QMessageBox::Yes)
            deletePage(m_list->currentRow());
    });
    connect(m_list, &QListWidget::currentRowChanged, this, [this](int r) { if (r >= 0) emit pageSelected(r); });
    connect(m_list->model(), &QAbstractItemModel::rowsMoved, this, [this](const QModelIndex&, int from, int, const QModelIndex&, int to) {
        QTimer::singleShot(0, this, [this, from, to] { movePage(from, to > from ? to - 1 : to); });
    });
    setModel(model);
}

void PageStrip::setModel(DocumentModel* m) {
    if (m_model) disconnect(m_model, nullptr, this, nullptr);
    m_model = m;
    if (m_model) {
        connect(m_model, &DocumentModel::documentChanged, this, &PageStrip::rebuild);
        connect(m_model, &DocumentModel::pageChanged, this, [this](int p) { m_dirty.insert(p); m_debounce->start(); });
    }
    rebuild();
}

int PageStrip::pageCount() const { return m_model ? m_model->doc().pages.size() : 0; }

void PageStrip::setCurrentPage(int p) {
    QSignalBlocker b(m_list);
    m_list->setCurrentRow(p);
}

void PageStrip::rebuild() {
    const int cur = std::max(0, m_list->currentRow());
    QSignalBlocker b(m_list);
    m_list->clear();
    if (!m_model) return;
    for (int i = 0; i < m_model->doc().pages.size(); ++i) {
        auto* it = new QListWidgetItem(m_model->doc().settings.spread ? QStringLiteral("Trang đôi %1").arg(i + 1) : QStringLiteral("Trang %1").arg(i + 1));
        m_list->addItem(it);
        refreshThumb(i);
    }
    m_list->setCurrentRow(std::min(cur, m_list->count() - 1));
}

void PageStrip::refreshThumb(int p) {
    if (!m_model || p < 0 || p >= m_list->count()) return;
    const QByteArray key = pageKey(m_model->doc(), p);
    auto it = m_iconCache.find(key);
    if (it == m_iconCache.end()) {
        ++m_renders;
        RenderOptions o;
        o.preview = true;
        o.includeBleed = false;
        o.proxyMaxEdge = 384;
        const QSizeF c = m_model->doc().canvasSizeMm();
        o.dpi = std::max(8, int(180 / (c.width() / 25.4)));
        if (m_iconCache.size() > 500) m_iconCache.clear();
        it = m_iconCache.insert(key, QIcon(QPixmap::fromImage(renderPage(m_model->doc(), p, *m_prov, o))));
    }
    m_list->item(p)->setIcon(*it);
}

void PageStrip::movePage(int from, int to) {
    if (!m_model || from == to || from < 0 || to < 0 || from >= pageCount() || to >= pageCount()) {
        rebuild();
        return;
    }
    m_model->editDocument([&](Document& d) { d.pages.move(from, to); }, QStringLiteral("Đổi thứ tự trang"));
    setCurrentPage(to);
    emit pageSelected(to);
}

void PageStrip::addPage() {
    if (!m_model) return;
    const int at = std::max(0, m_list->currentRow()) + 1;
    m_model->editDocument([&](Document& d) { Page p; p.id = newId(); d.pages.insert(std::min(at, int(d.pages.size())), p); }, QStringLiteral("Thêm trang"));
    setCurrentPage(std::min(at, pageCount() - 1));
    emit pageSelected(std::min(at, pageCount() - 1));
}

void PageStrip::duplicatePage(int i) {
    if (!m_model || i < 0 || i >= pageCount()) return;
    m_model->editDocument([&](Document& d) {
        Page p = d.pages[i];
        p.id = newId();
        for (auto& e : p.elements) e.id = newId();
        d.pages.insert(i + 1, p);
    }, QStringLiteral("Nhân bản trang"));
    setCurrentPage(i + 1);
    emit pageSelected(i + 1);
}

void PageStrip::deletePage(int i) {
    if (!m_model || pageCount() <= 1 || i < 0 || i >= pageCount()) return;
    m_model->editDocument([&](Document& d) { d.pages.removeAt(i); }, QStringLiteral("Xóa trang"));
    const int sel = std::min(i, pageCount() - 1);
    setCurrentPage(sel);
    emit pageSelected(sel);
}

}  // namespace ni
