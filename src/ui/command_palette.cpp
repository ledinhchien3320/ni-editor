#include "command_palette.h"
#include <QAction>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QRegularExpression>
#include <QStyledItemDelegate>
#include <QTableWidget>
#include <QVBoxLayout>
#include "text_fold.h"
#include "theme.h"

namespace ni {

namespace {
enum Roles { RunRole = Qt::UserRole + 1, SubtitleRole, ShortcutRole, IconRole };

class PaletteDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const override { return {0, 44}; }
    void paint(QPainter* p, const QStyleOptionViewItem& opt, const QModelIndex& idx) const override {
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        const QRect r = opt.rect.adjusted(4, 1, -4, -1);
        if (opt.state & QStyle::State_Selected) {
            p->setPen(Qt::NoPen);
            p->setBrush(theme::bg2);
            p->drawRoundedRect(r, 6, 6);
        }
        const QString icon = idx.data(IconRole).toString();
        if (!icon.isEmpty()) p->drawPixmap(r.left() + 10, r.center().y() - 9, niconPixmap(icon, 18, opt.state & QStyle::State_Selected ? theme::accent : theme::muted));
        QFont f = opt.font;
        f.setPixelSize(13);
        p->setFont(f);
        p->setPen(theme::text);
        const QString sc = idx.data(ShortcutRole).toString();
        const int scW = sc.isEmpty() ? 0 : QFontMetrics(f).horizontalAdvance(sc) + 24;
        const QRect textR(r.left() + 38, r.top() + 4, r.width() - 46 - scW, 20);
        p->drawText(textR, Qt::AlignLeft | Qt::AlignVCenter, QFontMetrics(f).elidedText(idx.data(Qt::DisplayRole).toString(), Qt::ElideRight, textR.width()));
        QFont small = f;
        small.setPixelSize(11);
        p->setFont(small);
        p->setPen(theme::muted);
        p->drawText(QRect(textR.left(), textR.bottom(), textR.width(), 16), Qt::AlignLeft | Qt::AlignVCenter, idx.data(SubtitleRole).toString());
        if (!sc.isEmpty()) {
            const QRect chip(r.right() - scW + 6, r.center().y() - 11, scW - 14, 22);
            p->setPen(theme::border);
            p->setBrush(theme::bg1);
            p->drawRoundedRect(chip, 5, 5);
            p->setPen(theme::muted);
            p->drawText(chip, Qt::AlignCenter, sc);
        }
        p->restore();
    }
};
}  // namespace

CommandPalette::CommandPalette(QWidget* parent) : QDialog(parent, Qt::Popup | Qt::FramelessWindowHint) {
    setObjectName("panel");
    setAttribute(Qt::WA_StyledBackground);
    resize(620, 440);
    auto* v = new QVBoxLayout(this);
    v->setContentsMargins(10, 10, 10, 10);
    v->setSpacing(8);
    m_search = new QLineEdit;
    m_search->setObjectName("paletteSearch");
    m_search->setPlaceholderText(QStringLiteral("Tìm lệnh hoặc mẫu… (gõ không dấu cũng được)"));
    m_search->addAction(nicon("search"), QLineEdit::LeadingPosition);
    m_search->setMinimumHeight(38);
    m_search->installEventFilter(this);
    v->addWidget(m_search);
    m_list = new QListWidget;
    m_list->setObjectName("paletteList");
    m_list->setItemDelegate(new PaletteDelegate(m_list));
    m_list->setFrameShape(QFrame::NoFrame);
    m_list->setUniformItemSizes(true);
    v->addWidget(m_list, 1);
    auto* hint = new QLabel(QStringLiteral("↑↓ chọn · Enter chạy · Esc đóng"));
    hint->setObjectName("muted");
    v->addWidget(hint);
    connect(m_search, &QLineEdit::textChanged, this, &CommandPalette::filter);
    connect(m_list, &QListWidget::itemActivated, this, [this] { runCurrent(); });
}

void CommandPalette::addCommand(const QString& title, const QString& subtitle, const QString& icon, std::function<void()> run, const QString& shortcut) {
    auto* it = new QListWidgetItem(title);
    it->setData(RunRole, int(m_runs.size()));
    it->setData(SubtitleRole, subtitle);
    it->setData(ShortcutRole, shortcut);
    it->setData(IconRole, icon);
    m_runs.push_back(std::move(run));
    m_list->addItem(it);
    if (!m_list->currentItem()) m_list->setCurrentRow(0);
    if (!m_search->text().isEmpty()) filter(m_search->text());
}

void CommandPalette::addAction(QAction* a, const QString& group) {
    QString title = a->text();
    title.remove(QRegularExpression("&(?!&)")).replace("&&", "&").remove(QRegularExpression("\\t.*$"));
    addCommand(title, group, QString(), [a] { a->trigger(); }, a->shortcut().toString(QKeySequence::NativeText));
}

int CommandPalette::visibleCount() const {
    int n = 0;
    for (int i = 0; i < m_list->count(); ++i) n += !m_list->item(i)->isHidden();
    return n;
}

void CommandPalette::filter(const QString& q) {
    QListWidgetItem* first = nullptr;
    for (int i = 0; i < m_list->count(); ++i) {
        QListWidgetItem* it = m_list->item(i);
        const bool show = foldedMatch(it->text() + " " + it->data(SubtitleRole).toString(), q);
        it->setHidden(!show);
        if (show && !first) first = it;
    }
    m_list->setCurrentItem(first);
}

void CommandPalette::runCurrent() {
    QListWidgetItem* it = m_list->currentItem();
    if (!it || it->isHidden()) return;
    const auto run = m_runs[it->data(RunRole).toInt()];
    accept();
    if (run) run();
}

bool CommandPalette::eventFilter(QObject* o, QEvent* e) {
    if (o == m_search && e->type() == QEvent::KeyPress) {
        auto* k = static_cast<QKeyEvent*>(e);
        if (k->key() == Qt::Key_Down || k->key() == Qt::Key_Up) {
            const int step = k->key() == Qt::Key_Down ? 1 : -1;
            int r = m_list->currentRow();
            for (int i = 0; i < m_list->count(); ++i) {
                r = (r + step + m_list->count()) % m_list->count();
                if (!m_list->item(r)->isHidden()) break;
            }
            m_list->setCurrentRow(r);
            return true;
        }
        if (k->key() == Qt::Key_Return || k->key() == Qt::Key_Enter) {
            runCurrent();
            return true;
        }
    }
    return QDialog::eventFilter(o, e);
}

ShortcutsDialog::ShortcutsDialog(QWidget* parent) : QDialog(parent) {
    setWindowTitle(QStringLiteral("Phím tắt"));
    resize(560, 640);
    auto* v = new QVBoxLayout(this);
    auto* t = new QTableWidget;
    t->setObjectName("shortcutTable");
    t->setColumnCount(2);
    t->setHorizontalHeaderLabels({QStringLiteral("Thao tác"), QStringLiteral("Phím")});
    t->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    t->verticalHeader()->hide();
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setSelectionMode(QAbstractItemView::NoSelection);
    const QList<QPair<QString, QString>> rows = {
        {QStringLiteral("Tìm lệnh / mẫu"), "Ctrl+K"},
        {QStringLiteral("Lưu & mở ảnh tiếp theo trong khay"), "Ctrl+Enter"},
        {QStringLiteral("Lưu"), "Ctrl+S"},
        {QStringLiteral("Xuất file"), "Ctrl+E"},
        {QStringLiteral("Hoàn tác / Làm lại"), "Ctrl+Z / Ctrl+Shift+Z"},
        {QStringLiteral("Nhân bản"), "Ctrl+D"},
        {QStringLiteral("Xóa"), "Delete"},
        {QStringLiteral("Nhóm lại"), "Ctrl+G"},
        {QStringLiteral("Tách nhóm"), "Ctrl+Shift+G"},
        {QStringLiteral("Lên / xuống một lớp"), "Ctrl+] / Ctrl+["},
        {QStringLiteral("Dịch chuyển 0,5 mm (5 mm khi giữ Shift)"), QStringLiteral("Phím mũi tên")},
        {QStringLiteral("Chọn thêm / bỏ chọn"), QStringLiteral("Shift + nhấp")},
        {QStringLiteral("Chọn một dòng trong cụm chữ"), QStringLiteral("Nhấp đúp")},
        {QStringLiteral("Kéo không hít vào đường gióng"), QStringLiteral("Giữ Alt")},
        {QStringLiteral("So trước / sau (ẩn decor)"), QStringLiteral("Giữ \\")},
        {QStringLiteral("Xem toàn màn hình"), "F"},
        {QStringLiteral("Thoát toàn màn hình"), "Esc"},
        {QStringLiteral("Vừa màn hình"), "Ctrl+0"},
        {QStringLiteral("Phóng 100%"), "Ctrl+1"},
        {QStringLiteral("Phóng to / thu nhỏ"), QStringLiteral("Ctrl + cuộn chuột")},
        {QStringLiteral("Bảng phím tắt"), "Ctrl+/"},
    };
    t->setRowCount(rows.size());
    for (int r = 0; r < rows.size(); ++r) {
        t->setItem(r, 0, new QTableWidgetItem(rows[r].first));
        auto* k = new QTableWidgetItem(rows[r].second);
        k->setForeground(theme::accent);
        t->setItem(r, 1, k);
    }
    t->resizeColumnToContents(1);
    v->addWidget(t);
}

}  // namespace ni
