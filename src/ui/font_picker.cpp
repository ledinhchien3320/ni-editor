#include "font_picker.h"
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QTabBar>
#include <QVBoxLayout>

namespace ni {

FontPicker::FontPicker(FontLibrary* lib, QWidget* parent) : QWidget(parent), m_lib(lib) {
    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);
    m_search = new QLineEdit;
    m_search->setPlaceholderText(QStringLiteral("Tìm font…"));
    m_search->setClearButtonEnabled(true);
    lay->addWidget(m_search);
    m_tabs = new QTabBar;
    for (const QString& t : {QStringLiteral("Tất cả"), QStringLiteral("Yêu thích"), QStringLiteral("Gần đây"), QStringLiteral("Viết tay"),
                             QStringLiteral("Có chân"), QStringLiteral("Hiện đại"), QStringLiteral("Trang trí"), QStringLiteral("Hàn/Trung"), QStringLiteral("Của tôi")})
        m_tabs->addTab(t);
    m_tabs->setExpanding(false);
    m_tabs->setUsesScrollButtons(true);
    lay->addWidget(m_tabs);
    m_list = new QListWidget;
    m_list->setUniformItemSizes(false);
    m_list->setMinimumHeight(260);
    lay->addWidget(m_list, 1);
    auto* row = new QHBoxLayout;
    auto* fav = new QPushButton(QStringLiteral("★ Yêu thích"));
    auto* add = new QPushButton(QStringLiteral("Thêm font…"));
    row->addWidget(fav);
    row->addWidget(add);
    lay->addLayout(row);

    connect(m_search, &QLineEdit::textChanged, this, &FontPicker::refresh);
    connect(m_tabs, &QTabBar::currentChanged, this, &FontPicker::refresh);
    connect(m_list, &QListWidget::itemClicked, this, [this](QListWidgetItem* it) {
        const QString fam = it->data(Qt::UserRole).toString();
        m_lib->markUsed(fam);
        emit fontChosen(fam);
    });
    connect(fav, &QPushButton::clicked, this, [this] {
        auto* it = m_list->currentItem();
        if (!it) return;
        const QString fam = it->data(Qt::UserRole).toString();
        m_lib->setFavorite(fam, !m_lib->favorites().contains(fam));
        refresh();
    });
    connect(add, &QPushButton::clicked, this, [this] {
        const QString f = QFileDialog::getOpenFileName(this, QStringLiteral("Chọn font"), QString(), QStringLiteral("Font (*.ttf *.otf)"));
        if (f.isEmpty()) return;
        QString err;
        if (!m_lib->importUserFont(f, &err)) QMessageBox::warning(this, QStringLiteral("Không thêm được font"), err);
        refresh();
    });
    refresh();
}

void FontPicker::setFilterTab(Tab t) {
    m_tabs->setCurrentIndex(int(t));
    refresh();
}

void FontPicker::setSearch(const QString& s) { m_search->setText(s); }

void FontPicker::setCurrentFamily(const QString& fam) {
    for (int i = 0; i < m_list->count(); ++i)
        if (m_list->item(i)->data(Qt::UserRole).toString() == fam) m_list->setCurrentRow(i);
}

QStringList FontPicker::visibleFamilies() const {
    QStringList out;
    for (int i = 0; i < m_list->count(); ++i) out << m_list->item(i)->data(Qt::UserRole).toString();
    return out;
}

void FontPicker::refresh() {
    QStringList fams;
    const Tab tab = Tab(std::max(0, m_tabs->currentIndex()));
    auto byCat = [&](FontCategory c) { for (const auto& f : m_lib->fonts(c)) fams << f.family; };
    switch (tab) {
        case All: for (const auto& f : m_lib->fonts()) fams << f.family; break;
        case Favorites: fams = m_lib->favorites(); break;
        case Recent: fams = m_lib->recent(); break;
        case Script: byCat(FontCategory::Script); break;
        case Serif: byCat(FontCategory::Serif); break;
        case Sans: byCat(FontCategory::Sans); break;
        case Display: byCat(FontCategory::Display); break;
        case Cjk: byCat(FontCategory::Cjk); break;
        case User: byCat(FontCategory::User); break;
    }
    const QString q = m_search->text().trimmed();
    const QStringList favs = m_lib->favorites();
    m_list->clear();
    for (const QString& fam : fams) {
        if (!q.isEmpty() && !fam.contains(q, Qt::CaseInsensitive)) continue;
        auto* it = new QListWidgetItem((favs.contains(fam) ? QStringLiteral("★ ") : QString()) + fam + QStringLiteral(" — Minh ♡ Lan · Ngày chung đôi"));
        it->setData(Qt::UserRole, fam);
        QFont f(fam);
        f.setPointSize(15);
        it->setFont(f);
        it->setToolTip(fam);
        m_list->addItem(it);
    }
}

}  // namespace ni
