#include "welcome_screen.h"
#include <QDragEnterEvent>
#include <QFileInfo>
#include <QGridLayout>
#include <QLabel>
#include <QListWidget>
#include <QMimeData>
#include <QPushButton>
#include <QSettings>
#include <QStyle>
#include <QToolButton>
#include <QVBoxLayout>
#include "theme.h"

namespace ni {

void addRecentFile(const QString& path) {
    QStringList r = QSettings().value("recentFiles").toStringList();
    r.removeAll(path);
    r.prepend(path);
    QSettings().setValue("recentFiles", r.mid(0, 12));
}

QStringList recentFiles() {
    QStringList out;
    for (const QString& f : QSettings().value("recentFiles").toStringList()) if (QFileInfo::exists(f)) out << f;
    return out;
}

static QToolButton* card(const QString& icon, const QString& title, const QString& sub) {
    auto* b = new QToolButton;
    b->setObjectName("card");
    b->setIcon(nicon(icon));
    b->setIconSize(QSize(26, 26));
    b->setText(title + "\n" + sub);
    b->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
    b->setMinimumSize(168, 112);
    b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    b->setCursor(Qt::PointingHandCursor);
    return b;
}

WelcomeScreen::WelcomeScreen(QWidget* parent) : QWidget(parent) {
    setObjectName("welcome");
    setAcceptDrops(true);
    setStyleSheet(QStringLiteral(
        "QWidget#welcome { background: %1; }"
        "QToolButton#card { background: %2; border: 1px solid %3; border-radius: 12px; padding: 14px; font-size: 12px; text-align: left; }"
        "QToolButton#card:hover { border-color: %4; background: #26272C; }"
        "QToolButton#card:focus { border-color: %4; }"
        "QWidget#dropZone { border: 1.5px dashed #4A4C53; border-radius: 16px; background: #1C1D21; }"
        "QWidget#dropZone[hot=\"true\"] { border-color: %4; background: #2A241D; }")
        .arg(theme::bg0.name(), theme::bg1.name(), theme::border.name(), theme::accent.name()));

    auto* outer = new QHBoxLayout(this);
    outer->setContentsMargins(56, 44, 56, 44);
    outer->setSpacing(40);

    // Two columns of capped width, centred: on a wide screen the empty space goes to the edges instead of
    // stretching the recent-files list and its button across the window.
    auto* mainBox = new QWidget;
    mainBox->setMaximumWidth(780);
    auto* main = new QVBoxLayout(mainBox);
    main->setContentsMargins(0, 0, 0, 0);
    main->setSpacing(18);
    auto* brand = new QLabel(QStringLiteral("NI Editor"));
    brand->setObjectName("hero");
    auto* tag = new QLabel(QStringLiteral("NAMITALY STUDIO  ·  GLOW HOUSE"));
    tag->setObjectName("muted");
    tag->setStyleSheet("letter-spacing: 3px; font-size: 11px;");
    main->addWidget(brand);
    main->addWidget(tag);
    main->addSpacing(10);

    m_drop = new QWidget;
    m_drop->setObjectName("dropZone");
    m_drop->setAttribute(Qt::WA_StyledBackground);
    m_drop->setMinimumHeight(240);
    auto* dl = new QVBoxLayout(m_drop);
    dl->setAlignment(Qt::AlignCenter);
    auto* dropIcon = new QLabel;
    dropIcon->setPixmap(niconPixmap("images", 44, theme::accent));
    dropIcon->setAlignment(Qt::AlignCenter);
    auto* dropTitle = new QLabel(QStringLiteral("Kéo ảnh hoặc cả thư mục ảnh vào đây"));
    dropTitle->setObjectName("title");
    dropTitle->setAlignment(Qt::AlignCenter);
    auto* dropSub = new QLabel(QStringLiteral("Ảnh vào khay để decor lần lượt · Lưu & ảnh tiếp bằng Ctrl+Enter · Kết quả nằm trong thư mục Namitaly Decor"));
    dropSub->setObjectName("muted");
    dropSub->setAlignment(Qt::AlignCenter);
    dropSub->setWordWrap(true);
    auto* btns = new QHBoxLayout;
    btns->setAlignment(Qt::AlignCenter);
    auto* pick = new QPushButton(nicon("image-plus"), QStringLiteral(" Chọn ảnh…"));
    pick->setObjectName("primary");
    auto* folder = new QPushButton(nicon("folder-open"), QStringLiteral(" Chọn thư mục…"));
    connect(pick, &QPushButton::clicked, this, &WelcomeScreen::choosePhotosRequested);
    connect(folder, &QPushButton::clicked, this, &WelcomeScreen::chooseFolderRequested);
    btns->addWidget(pick);
    btns->addWidget(folder);
    dl->addWidget(dropIcon);
    dl->addSpacing(6);
    dl->addWidget(dropTitle);
    dl->addWidget(dropSub);
    dl->addSpacing(12);
    dl->addLayout(btns);
    main->addWidget(m_drop);

    auto* startTitle = new QLabel(QStringLiteral("TẠO THIẾT KẾ MỚI"));
    startTitle->setObjectName("sectionTitle");
    main->addWidget(startTitle);
    auto* grid = new QGridLayout;
    grid->setSpacing(12);
    const struct { const char* icon; QString title, sub, kind; } cards[] = {
        {"layout-template", QStringLiteral("Ghép ảnh"), QStringLiteral("In 20×30, 30×30…"), "collage"},
        {"square-dashed-mouse-pointer", QStringLiteral("Mạng xã hội"), QStringLiteral("Bài 2:3, 4:5, Story 9:16"), "social"},
        {"book-open", QStringLiteral("Album 25×35"), QStringLiteral("Trang đôi, tự dàn"), "album-25x35"},
        {"book-open", QStringLiteral("Album 25×30"), QStringLiteral("Trang đôi, tự dàn"), "album-25x30"},
        {"book-open", QStringLiteral("Album 30×40"), QStringLiteral("Trang đôi, tự dàn"), "album-30x40"},
        {"file-plus", QStringLiteral("Tùy chỉnh"), QStringLiteral("Tự đặt kích thước"), "custom"},
    };
    int i = 0;
    for (const auto& c : cards) {
        auto* b = card(c.icon, c.title, c.sub);
        connect(b, &QToolButton::clicked, this, [this, k = c.kind] { emit newDesignRequested(k); });
        grid->addWidget(b, i / 3, i % 3);
        ++i;
    }
    main->addLayout(grid);
    main->addStretch();
    outer->addStretch(1);
    outer->addWidget(mainBox, 3);

    auto* sideBox = new QWidget;
    sideBox->setMinimumWidth(280);
    sideBox->setMaximumWidth(380);
    auto* side = new QVBoxLayout(sideBox);
    side->setContentsMargins(0, 0, 0, 0);
    auto* recentTitle = new QLabel(QStringLiteral("GẦN ĐÂY"));
    recentTitle->setObjectName("sectionTitle");
    m_recent = new QListWidget;
    m_recent->setMinimumWidth(280);
    connect(m_recent, &QListWidget::itemActivated, this, [this](QListWidgetItem* it) { emit openFileRequested(it->data(Qt::UserRole).toString()); });
    connect(m_recent, &QListWidget::itemClicked, this, [this](QListWidgetItem* it) { emit openFileRequested(it->data(Qt::UserRole).toString()); });
    auto* open = new QPushButton(nicon("folder-open"), QStringLiteral(" Mở thiết kế…"));
    connect(open, &QPushButton::clicked, this, [this] { emit openFileRequested(QString()); });
    side->addSpacing(78);
    side->addWidget(recentTitle);
    side->addWidget(m_recent, 1);
    side->addWidget(open);
    outer->addWidget(sideBox, 1);
    outer->addStretch(1);
    refreshRecent();
}

void WelcomeScreen::refreshRecent() {
    m_recent->clear();
    for (const QString& f : recentFiles()) {
        auto* it = new QListWidgetItem(nicon("layout-template"), QFileInfo(f).completeBaseName() + "\n" + QFileInfo(f).absolutePath());
        it->setData(Qt::UserRole, f);
        it->setSizeHint(QSize(0, 46));
        m_recent->addItem(it);
    }
    if (m_recent->count() == 0) {
        auto* it = new QListWidgetItem(QStringLiteral("Chưa có thiết kế nào"));
        it->setFlags(Qt::NoItemFlags);
        m_recent->addItem(it);
    }
}

void WelcomeScreen::dragEnterEvent(QDragEnterEvent* e) {
    if (!e->mimeData()->hasUrls()) return;
    e->acceptProposedAction();
    m_drop->setProperty("hot", true);
    m_drop->style()->unpolish(m_drop);
    m_drop->style()->polish(m_drop);
}

void WelcomeScreen::dragLeaveEvent(QDragLeaveEvent*) {
    m_drop->setProperty("hot", false);
    m_drop->style()->unpolish(m_drop);
    m_drop->style()->polish(m_drop);
}

void WelcomeScreen::dropEvent(QDropEvent* e) {
    dragLeaveEvent(nullptr);
    QStringList paths;
    for (const QUrl& u : e->mimeData()->urls()) if (u.isLocalFile()) paths << u.toLocalFile();
    if (paths.isEmpty()) return;
    e->acceptProposedAction();
    emit photosDropped(paths);
}

}  // namespace ni
