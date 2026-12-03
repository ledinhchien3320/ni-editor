#include "main_window.h"
#include "auto_album_dialog.h"
#include "layers_panel.h"
#include "layout_suggestion_bar.h"
#include "photo_pool_panel.h"
#include "command_palette.h"
#include "renderer.h"
#include <QJsonObject>
#include <QJsonDocument>
#include <QJsonArray>
#include "paths.h"
#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QDesktopServices>
#include <QDir>
#include <QDockWidget>
#include <QFileDialog>
#include <QFileInfo>
#include <QInputDialog>
#include <QLabel>
#include <QLockFile>
#include <QMenuBar>
#include <QMessageBox>
#include <QProgressDialog>
#include <QPushButton>
#include <QRegularExpression>
#include <QSettings>
#include <QMenu>
#include <QGuiApplication>
#include <QShortcut>
#include <QStandardPaths>
#include <QStatusBar>
#include <QThread>
#include <QTimer>
#include <QToolBar>
#include <QUrl>
#include <atomic>
#include "auto_layout.h"
#include "canvas_view.h"
#include "crop.h"
#include "crop_tool.h"
#include "dialogs.h"
#include "document_json.h"
#include "exporter.h"
#include "face_detector.h"
#include "page_strip.h"
#include "floating_text_bar.h"
#include "photo_tray.h"
#include "photo_tray_widget.h"
#include "theme.h"
#include "toast.h"
#include "welcome_screen.h"
#include <QButtonGroup>
#include <QHBoxLayout>
#include <QScrollArea>
#include <QSplitter>
#include <QStackedWidget>
#include <QToolButton>
#include <QVBoxLayout>
#include "properties_panel.h"
#include "template_browser.h"

namespace ni {

namespace {
QString autosaveDir() { return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/autosave"; }
const char* kImageFilter = "Ảnh (*.jpg *.jpeg *.png *.tif *.tiff *.webp)";

Document defaultDocument() {
    Document d;
    d.settings.kind = DocKind::Collage;
    d.settings.pageSizeMm = QSizeF(210, 297);
    d.settings.bleedMm = 3;
    d.pages << Page{newId(), {}, {}};
    return d;
}
}  // namespace

MainWindow::MainWindow(FontLibrary* fonts, QWidget* parent) : QMainWindow(parent), m_fonts(fonts) {
    m_sessionId = newId();
    QDir().mkpath(autosaveDir());
    m_sessionLock = std::make_unique<QLockFile>(autosaveDir() + "/session-" + m_sessionId + ".lock");
    m_sessionLock->tryLock(0);
    m_prov = std::make_unique<ImageProvider>(QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/proxies");
    m_lib.loadDir(ni::assetsDir() + "/templates", nullptr);
    m_lib.loadDir(userTemplateDir(), nullptr);
    m_model = std::make_unique<DocumentModel>(defaultDocument());
    buildUi();
    buildMenus();
    attachModel();
    m_autosave = new QTimer(this);
    m_autosave->setInterval(2 * 60 * 1000);
    connect(m_autosave, &QTimer::timeout, this, &MainWindow::autosave);
    m_autosave->start();
    resize(1500, 950);
}

MainWindow::~MainWindow() {
    // m_model is destroyed before our QObject base disconnects us. Since Qt 6.8 ~QUndoStack emits cleanChanged when
    // the stack was dirty, which would call updateTitle() on a half-destroyed window (crash on macOS/libc++, where the
    // unique_ptr is already null). Cut the model's connections to this window first.
    if (m_model) {
        m_model->undoStack()->disconnect(this);
        m_model->disconnect(this);
    }
    // Background work that reads images must stop before m_prov (a member) is destroyed.
    if (m_tray) m_tray->stopThumbnails();
    if (m_suggest) m_suggest->stop();
    if (m_pool) m_pool->stop();
    if (m_exports) m_exports->waitForDone();
    // Clean exit: this session's autosave is no longer needed (other running sessions keep theirs).
    QFile::remove(autosavePath());
    QFile::remove(autosavePath() + ".path");
    if (m_sessionLock) m_sessionLock->unlock();
}

void MainWindow::buildUi() {
    m_exports = std::make_unique<ExportQueue>(m_prov.get(), m_fonts);
    m_canvas = new CanvasView(m_model.get(), m_prov.get(), m_fonts);
    // Draw the canvas through the graphics card. Must happen before anything is parented to the viewport.
    if (QSettings().value("view/gpuCanvas", true).toBool()) m_canvas->enableGpu();
    m_browser = new TemplateBrowser(&m_lib, m_prov.get());
    m_props = new PropertiesPanel(m_model.get(), m_fonts, m_prov.get());
    m_strip = new PageStrip(m_model.get(), m_prov.get());
    m_tray = new PhotoTrayWidget(m_prov.get());
    m_floatBar = new FloatingTextBar(m_canvas, m_fonts);

    m_stack = new QStackedWidget;
    m_welcome = new WelcomeScreen;
    m_stack->addWidget(m_welcome);

    m_editor = new QWidget;
    auto* ev = new QVBoxLayout(m_editor);
    ev->setContentsMargins(0, 0, 0, 0);
    ev->setSpacing(0);
    buildGridMenu();
    ev->addWidget(m_topBar = buildTopBar());
    auto* row = new QHBoxLayout;
    row->setSpacing(0);
    row->addWidget(m_railWidget = buildRail());
    auto* split = new QSplitter(Qt::Horizontal);
    split->setChildrenCollapsible(false);
    m_leftStack = new QStackedWidget;
    m_leftStack->setObjectName("panel");
    m_leftStack->setAttribute(Qt::WA_StyledBackground);
    m_leftStack->addWidget(m_browser);
    m_layers = new LayersPanel;
    m_leftStack->addWidget(m_layers);
    m_pool = new PhotoPoolPanel(m_prov.get());
    m_leftStack->addWidget(m_pool);
    connect(m_pool, &PhotoPoolPanel::addRequested, this, [this] {
        const QStringList fs = QFileDialog::getOpenFileNames(this, QStringLiteral("Thêm ảnh vào kho"), QSettings().value("lastImageDir").toString(), kImageFilter);
        if (fs.isEmpty()) return;
        QSettings().setValue("lastImageDir", QFileInfo(fs.first()).absolutePath());
        addToPhotoPool(*m_model, fs);
    });
    connect(m_pool, &PhotoPoolPanel::photosDropped, this, [this](const QStringList& fs) { addToPhotoPool(*m_model, fs); });
    connect(m_pool, &PhotoPoolPanel::autoAlbumRequested, this, &MainWindow::openAutoAlbum);
    m_leftStack->setMinimumWidth(300);
    split->addWidget(m_leftStack);
    auto* center = new QWidget;
    auto* cv = new QVBoxLayout(center);
    cv->setContentsMargins(0, 0, 0, 0);
    cv->setSpacing(0);
    cv->addWidget(m_canvas, 1);
    m_suggest = new LayoutSuggestionBar(&m_lib, m_prov.get());
    connect(m_suggest, &LayoutSuggestionBar::hovered, this, &MainWindow::previewTemplate);
    connect(m_suggest, &LayoutSuggestionBar::left, this, &MainWindow::clearTemplatePreview);
    connect(m_suggest, &LayoutSuggestionBar::activated, this, [this](const QString& id) {
        clearTemplatePreview();
        applyTemplateToPage(id);
    });
    cv->addWidget(m_suggest);
    m_bottom = new QStackedWidget;
    m_bottom->addWidget(m_tray);
    m_bottom->addWidget(m_strip);
    cv->addWidget(m_bottom);
    split->addWidget(center);
    split->addWidget(m_props);
    split->setStretchFactor(0, 0);
    split->setStretchFactor(1, 1);
    split->setStretchFactor(2, 0);
    split->setSizes({380, 900, 340});
    row->addWidget(split, 1);
    ev->addLayout(row, 1);
    m_stack->addWidget(m_editor);
    setCentralWidget(m_stack);
    m_stripDock = m_bottom;

    // Editor tips only make sense in the editor; the welcome screen explains itself.
    auto updateStatusTips = [this] {
        if (m_stack->currentWidget() == m_editor)
            statusBar()->showMessage(QStringLiteral("Kéo ảnh vào khay hoặc khung · Nhấp đúp ảnh để cắt · Bấm đúp vào cụm chữ để chọn từng dòng · Alt khi kéo để tắt hít"));
        else
            statusBar()->clearMessage();
    };
    connect(m_stack, &QStackedWidget::currentChanged, this, updateStatusTips);
    updateStatusTips();

    connect(m_canvas, &CanvasView::selectionChanged, this, [this](const QStringList& ids) {
        m_props->setSelection(currentPage(), ids);
        m_layers->setSelection(ids);
    });
    connect(m_layers, &LayersPanel::selectionRequested, m_canvas, &CanvasView::selectIds);
    connect(m_canvas, &CanvasView::zoomChanged, this, [this](double z) {
        const double screenPxPerMm = logicalDpiX() / 25.4;
        m_zoomLabel->setText(QStringLiteral("%1%").arg(qRound(z / screenPxPerMm * 100)));
    });
    connect(m_canvas, &CanvasView::templateDropped, this, [this](const QString& id, QPointF pos) { insertTextDecor(id, pos); });
    connect(m_strip, &PageStrip::pageSelected, this, &MainWindow::setPage);
    connect(m_browser, &TemplateBrowser::applyTemplate, this, &MainWindow::applyTemplateToPage);
    connect(m_browser, &TemplateBrowser::insertTextDecor, this, [this](const QString& id) { insertTextDecor(id); });
    connect(m_browser, &TemplateBrowser::insertDecoration, this, &MainWindow::insertDecoration);
    connect(m_browser, &TemplateBrowser::previewRequested, this, &MainWindow::previewTemplate);
    connect(m_browser, &TemplateBrowser::previewCleared, this, &MainWindow::clearTemplatePreview);
    connect(m_props, &PropertiesPanel::requestCropTool, this, &MainWindow::openCropTool);
    connect(m_props, &PropertiesPanel::requestReplaceImage, this, &MainWindow::replaceImage);
    connect(m_props, &PropertiesPanel::requestBlurredBackground, this, &MainWindow::chooseBlurredBackground);
    connect(m_props, &PropertiesPanel::selectionReplaced, this, [this](const QStringList& ids) { m_canvas->selectIds(ids); });

    // photo tray
    connect(m_tray, &PhotoTrayWidget::photoActivated, this, &MainWindow::openTrayPhoto);
    connect(m_tray, &PhotoTrayWidget::saveAndNextRequested, this, &MainWindow::saveAndNext);
    connect(m_tray, &PhotoTrayWidget::syncRequested, this, &MainWindow::syncTo);
    connect(m_tray, &PhotoTrayWidget::photosAdded, this, [this](const QStringList& added) {
        if (m_trayPhoto.isEmpty() && !added.isEmpty()) openTrayPhoto(added.first());
    });
    connect(m_tray, &PhotoTrayWidget::addRequested, this, [this] {
        const QStringList fs = QFileDialog::getOpenFileNames(this, QStringLiteral("Thêm ảnh vào khay"), QSettings().value("lastImageDir").toString(), kImageFilter);
        if (fs.isEmpty()) return;
        QSettings().setValue("lastImageDir", QFileInfo(fs.first()).absolutePath());
        m_tray->addPhotos(collectPhotos(fs));
    });
    connect(m_exports.get(), &ExportQueue::pendingChanged, m_tray, &PhotoTrayWidget::setPendingExports);
    connect(m_exports.get(), &ExportQueue::finished, this, [this](const QString& photo, bool ok, const QString& err) {
        if (photo.startsWith("quick:")) {
            if (ok) showToast(m_stack, QStringLiteral("Đã xuất nhanh vào %1").arg(QDir::toNativeSeparators(photo.mid(6))), ToastKind::Success);
            else showToast(m_stack, QStringLiteral("Không xuất được: %1").arg(err), ToastKind::Error, 6000);
            return;
        }
        m_tray->refreshStatus(photo);
        if (ok) showToast(m_stack, QStringLiteral("Đã lưu %1").arg(QFileInfo(trayPaths(photo).exportFile).fileName()), ToastKind::Success);
        else showToast(m_stack, QStringLiteral("Không xuất được %1: %2").arg(QFileInfo(photo).fileName(), err), ToastKind::Error, 6000);
    });

    // welcome screen
    connect(m_welcome, &WelcomeScreen::photosDropped, this, [this](const QStringList& paths) {
        const QStringList photos = collectPhotos(paths);
        if (photos.isEmpty()) {
            const QStringList designs = paths.filter(".nidesign");
            if (!designs.isEmpty()) openFile(designs.first());
            return;
        }
        openPhotos(photos);
    });
    connect(m_welcome, &WelcomeScreen::choosePhotosRequested, this, [this] {
        const QStringList fs = QFileDialog::getOpenFileNames(this, QStringLiteral("Chọn ảnh để decor"), QSettings().value("lastImageDir").toString(), kImageFilter);
        if (fs.isEmpty()) return;
        QSettings().setValue("lastImageDir", QFileInfo(fs.first()).absolutePath());
        openPhotos(collectPhotos(fs));
    });
    connect(m_welcome, &WelcomeScreen::chooseFolderRequested, this, [this] {
        const QString dir = QFileDialog::getExistingDirectory(this, QStringLiteral("Chọn thư mục ảnh"), QSettings().value("lastImageDir").toString());
        if (dir.isEmpty()) return;
        QSettings().setValue("lastImageDir", dir);
        openPhotos(collectPhotos({dir}));
    });
    connect(m_welcome, &WelcomeScreen::newDesignRequested, this, [this](const QString& k) { newDocument(k); });
    connect(m_welcome, &WelcomeScreen::openFileRequested, this, [this](const QString& f) {
        if (!f.isEmpty()) {
            openFile(f);
            return;
        }
        const QString pick = QFileDialog::getOpenFileName(this, QStringLiteral("Mở thiết kế"), QSettings().value("lastDir").toString(), QStringLiteral("Thiết kế NI Editor (*.nidesign)"));
        if (!pick.isEmpty()) openFile(pick);
    });
    m_stack->setCurrentWidget(m_welcome);
}

QWidget* MainWindow::buildTopBar() {
    auto* bar = new QWidget;
    bar->setObjectName("topbar");
    bar->setAttribute(Qt::WA_StyledBackground);
    bar->setFixedHeight(48);
    auto* l = new QHBoxLayout(bar);
    l->setContentsMargins(10, 4, 10, 4);
    l->setSpacing(4);
    auto tool = [&](const QString& icon, const QString& tip, auto fn) {
        auto* b = new QToolButton;
        b->setIcon(nicon(icon));
        b->setIconSize(QSize(18, 18));
        b->setToolTip(tip);
        connect(b, &QToolButton::clicked, this, fn);
        l->addWidget(b);
        return b;
    };
    auto* home = tool("layout-template", QStringLiteral("Màn hình chào"), [this] { if (maybeSave()) showWelcome(); });
    home->setObjectName("homeButton");
    m_docTitle = new QLabel;
    m_docTitle->setObjectName("title");
    m_saveState = new QLabel;
    m_saveState->setObjectName("muted");
    l->addSpacing(6);
    l->addWidget(m_docTitle);
    l->addSpacing(8);
    l->addWidget(m_saveState);
    l->addStretch();
    tool("undo-2", QStringLiteral("Hoàn tác (Ctrl+Z)"), [this] { m_model->undoStack()->undo(); });
    tool("redo-2", QStringLiteral("Làm lại (Ctrl+Shift+Z)"), [this] { m_model->undoStack()->redo(); });
    l->addSpacing(12);
    tool("zoom-out", QStringLiteral("Thu nhỏ"), [this] { m_canvas->setZoom(m_canvas->zoom() / 1.25); });
    l->addWidget(m_zoomLabel = new QLabel);
    m_zoomLabel->setMinimumWidth(44);
    m_zoomLabel->setAlignment(Qt::AlignCenter);
    tool("zoom-in", QStringLiteral("Phóng to"), [this] { m_canvas->setZoom(m_canvas->zoom() * 1.25); });
    tool("scan-eye", QStringLiteral("Vừa màn hình (Ctrl+0)"), [this] { m_canvas->zoomToFit(); });
    auto* grid = new QToolButton;
    grid->setObjectName("gridButton");
    grid->setIcon(nicon("grid-3x3"));
    grid->setIconSize(QSize(18, 18));
    grid->setToolTip(QStringLiteral("Lưới căn chỉnh"));
    grid->setMenu(m_gridMenu);
    grid->setPopupMode(QToolButton::InstantPopup);
    l->addWidget(grid);
    tool("columns-2", QStringLiteral("So trước / sau (giữ phím \\)"), [] {})->setObjectName("compareButton");
    tool("maximize", QStringLiteral("Xem toàn màn hình (F)"), [this] { setFocusMode(true); });
    l->addSpacing(12);
    auto* save = new QPushButton(nicon("save"), QStringLiteral(" Lưu"));
    connect(save, &QPushButton::clicked, this, [this] { if (!m_trayPhoto.isEmpty()) saveTrayDesign(); else this->save(); });
    l->addWidget(save);
    auto* exp = new QPushButton(nicon("download"), QStringLiteral(" Xuất"));
    exp->setObjectName("primary");
    exp->setObjectName("primary");
    connect(exp, &QPushButton::clicked, this, [this] { exportFile(); });
    l->addWidget(exp);
    auto* quick = new QToolButton;
    quick->setObjectName("quickExportButton");
    quick->setIcon(nicon("zap"));
    quick->setIconSize(QSize(18, 18));
    quick->setToolTip(QStringLiteral("Xuất nhanh"));
    quick->setPopupMode(QToolButton::InstantPopup);
    auto* qm = new QMenu(quick);
    const struct { const char* name; const char* icon; QString text; QuickPreset p; } presets[] = {
        {"quickPrint", "printer", QStringLiteral("In ấn — JPEG 100%, Adobe RGB, 300 dpi"), QuickPreset::Print},
        {"quickFacebook", "globe", QStringLiteral("Facebook — cạnh dài 2048 px, sRGB"), QuickPreset::Facebook},
        {"quickInstagram", "camera", QStringLiteral("Instagram — cạnh dài 1350 px, sRGB"), QuickPreset::Instagram},
        {"quickStory", "smartphone", QStringLiteral("Story / Reels — cạnh dài 1920 px, sRGB"), QuickPreset::Story},
        {"quickOriginal", "image", QStringLiteral("Ảnh gốc — giữ nguyên kích thước"), QuickPreset::Original}};
    for (const auto& pr : presets) {
        QAction* a = qm->addAction(nicon(pr.icon), pr.text);
        a->setObjectName(pr.name);
        connect(a, &QAction::triggered, this, [this, p = pr.p] { quickExport(p); });
    }
    quick->setMenu(qm);
    l->addWidget(quick);
    return bar;
}

void MainWindow::buildGridMenu() {
    m_gridMenu = new QMenu(QStringLiteral("Lưới căn chỉnh"), this);
    const int saved = QSettings().value("view/gridFlags", 0).toInt();
    const struct { const char* name; QString text; int flag; } items[] = {
        {"gridThirds", QStringLiteral("Bố cục 1/3"), CanvasView::GridThirds},
        {"gridCenter", QStringLiteral("Đường giữa"), CanvasView::GridCenter},
        {"gridCustom", QStringLiteral("Lưới 6 × 6"), CanvasView::GridCustom},
        {"gridSocial", QStringLiteral("Vùng an toàn mạng xã hội"), CanvasView::GridSocialSafe}};
    for (const auto& it : items) {
        QAction* a = m_gridMenu->addAction(it.text);
        a->setObjectName(it.name);
        a->setCheckable(true);
        a->setChecked(saved & it.flag);
        connect(a, &QAction::triggered, this, [this, flag = it.flag](bool on) {
            const int f = on ? (m_canvas->gridFlags() | flag) : (m_canvas->gridFlags() & ~flag);
            m_canvas->setGridFlags(f);
            QSettings().setValue("view/gridFlags", f);
        });
    }
    m_canvas->setGridFlags(saved);
}

CommandPalette* MainWindow::buildCommandPalette() {
    auto* pal = new CommandPalette(this);
    auto clean = [](QString t) { return t.remove(QRegularExpression("&(?!&)")).replace("&&", "&"); };
    std::function<void(QMenu*, const QString&)> walk = [&](QMenu* m, const QString& group) {
        for (QAction* a : m->actions()) {
            if (a->menu()) walk(a->menu(), group + QStringLiteral(" › ") + clean(a->text()));
            else if (!a->isSeparator() && a->isEnabled() && !a->text().isEmpty() && a->objectName() != "paletteAction") pal->addAction(a, group);
        }
    };
    for (QAction* m : menuBar()->actions())
        if (m->menu()) walk(m->menu(), clean(m->text()));
    if (auto* q = findChild<QToolButton*>("quickExportButton"); q && q->menu())
        for (QAction* a : q->menu()->actions()) {
            pal->addCommand(a->text(), QStringLiteral("Xuất nhanh"), "zap", [a] { a->trigger(); });
        }
    const struct { int i; const char* icon; QString name; } panels[] = {
        {0, "layout-template", QStringLiteral("Mở bảng Mẫu bố cục")}, {1, "type", QStringLiteral("Mở bảng Chữ")},
        {2, "sparkles", QStringLiteral("Mở bảng Decor")}, {3, "star", QStringLiteral("Mở Mẫu yêu thích")}, {4, "layers", QStringLiteral("Mở bảng Lớp")}};
    for (const auto& p : panels) pal->addCommand(p.name, QStringLiteral("Bảng bên trái"), p.icon, [this, i = p.i] { showLeftPanel(i); });
    pal->addCommand(QStringLiteral("Xem toàn màn hình"), QStringLiteral("Xem"), "maximize", [this] { setFocusMode(true); }, "F");
    for (const Template* t : m_lib.query("text")) {
        QStringList lines;
        for (const auto& tt : t->texts) lines << tt.text.simplified();
        pal->addCommand(QStringLiteral("Chèn chữ: ") + lines.join(QStringLiteral(" · ")).left(70), QStringLiteral("Mẫu chữ · ") + t->tags.join(", "), "type",
                        [this, id = t->id] { insertTextDecor(id); });
    }
    const DocKind k = m_model->doc().settings.kind;
    const QString layoutKind = k == DocKind::Album ? "album" : k == DocKind::Social ? "social" : k == DocKind::Collage ? "collage" : QString();
    if (!layoutKind.isEmpty())
        for (const Template* t : m_lib.query(layoutKind))
            pal->addCommand(QStringLiteral("Áp bố cục: ") + t->name, QStringLiteral("%1 ảnh · ").arg(t->imageCount) + t->tags.join(", "), "layout-template",
                            [this, id = t->id] { applyTemplateToPage(id); });
    return pal;
}

void MainWindow::openCommandPalette() {
    if (m_stack->currentWidget() != m_editor) return;
    std::unique_ptr<CommandPalette> pal(buildCommandPalette());
    const QRect g = geometry();
    pal->move(g.center().x() - pal->width() / 2, g.top() + 90);
    pal->exec();
}

void MainWindow::setFocusMode(bool on) {
    if (on == m_focusMode) return;
    if (on && m_stack->currentWidget() != m_editor) return;
    m_focusMode = on;
    for (QWidget* w : {m_topBar, m_railWidget, static_cast<QWidget*>(m_leftStack), static_cast<QWidget*>(m_props), static_cast<QWidget*>(m_bottom)})
        w->setVisible(!on);
    if (on) m_suggest->hide();
    else m_suggest->setPage(m_model->doc(), currentPage());
    menuBar()->setVisible(!on);
    statusBar()->setVisible(!on);
    if (m_floatBar) m_floatBar->setVisible(false);
    m_exitFocus->setEnabled(on);
    if (on) {
        m_wasMaximized = isMaximized();
        m_canvas->selectIds({});
        if (QGuiApplication::platformName() != "offscreen") showFullScreen();
        showToast(m_stack, QStringLiteral("Xem toàn màn hình · Esc để thoát · giữ \\ để so trước/sau"));
    } else if (isFullScreen()) {
        m_wasMaximized ? showMaximized() : showNormal();
    }
    QTimer::singleShot(0, m_canvas, [this] { m_canvas->zoomToFit(); });
}

void MainWindow::quickExport(QuickPreset preset) {
    QString dir;
    if (!m_trayPhoto.isEmpty()) dir = trayPaths(m_trayPhoto).folder;
    else if (!m_model->doc().filePath.isEmpty()) dir = QFileInfo(m_model->doc().filePath).absolutePath() + "/" + kDecorFolderName;
    else {
        dir = QFileDialog::getExistingDirectory(this, QStringLiteral("Chọn thư mục xuất"), QSettings().value("lastExportDir").toString());
        if (dir.isEmpty()) return;
        QSettings().setValue("lastExportDir", dir);
    }
    const Document doc = m_model->doc();
    ExportSettings s = quickExportSettings(preset, doc, dir);
    if (!m_trayPhoto.isEmpty()) s.namePattern.replace("{name}", QFileInfo(m_trayPhoto).completeBaseName());
    m_exports->enqueue(QStringLiteral("quick:") + dir, doc, s);
    showToast(m_stack, QStringLiteral("Đang xuất nhanh (chạy nền)…"));
}

QWidget* MainWindow::buildRail() {
    auto* rail = new QWidget;
    rail->setObjectName("rail");
    rail->setAttribute(Qt::WA_StyledBackground);
    rail->setFixedWidth(84);
    auto* l = new QVBoxLayout(rail);
    l->setContentsMargins(0, 10, 0, 10);
    l->setSpacing(2);
    m_rail = new QButtonGroup(this);
    m_rail->setExclusive(true);
    const struct { const char* icon; QString label; } items[] = {
        {"layout-template", QStringLiteral("Mẫu")}, {"type", QStringLiteral("Chữ")}, {"sparkles", QStringLiteral("Decor")},
        {"star", QStringLiteral("Yêu thích")}, {"layers", QStringLiteral("Lớp")}, {"images", QStringLiteral("Kho ảnh")}};
    int i = 0;
    for (const auto& it : items) {
        auto* b = new QToolButton;
        b->setObjectName("railButton");
        b->setIcon(nicon(it.icon));
        b->setIconSize(QSize(22, 22));
        b->setText(it.label);
        b->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        b->setCheckable(true);
        b->setFixedWidth(74);
        m_rail->addButton(b, i++);
        l->addWidget(b, 0, Qt::AlignHCenter);
    }
    l->addStretch();
    m_rail->button(0)->setChecked(true);
    connect(m_rail, &QButtonGroup::idClicked, this, &MainWindow::showLeftPanel);
    return rail;
}

void MainWindow::showLeftPanel(int i) {
    if (m_rail && m_rail->button(i)) m_rail->button(i)->setChecked(true);
    m_leftStack->setCurrentWidget(i == 4 ? static_cast<QWidget*>(m_layers) : i == 5 ? static_cast<QWidget*>(m_pool) : m_browser);
    const DocKind k = m_model->doc().settings.kind;
    switch (i) {
        case 0: m_browser->showKind(k == DocKind::Album ? "album" : k == DocKind::Social ? "social" : k == DocKind::PhotoDecor ? "text" : "collage"); break;
        case 1: m_browser->showKind("text"); break;
        case 2: m_browser->showKind("decor"); break;
        case 3: m_browser->showKind("favorites"); break;
        default: break;
    }
}

bool MainWindow::isWelcomeVisible() const { return m_stack->currentWidget() == m_welcome; }

void MainWindow::showWelcome() {
    m_welcome->refreshRecent();
    m_stack->setCurrentWidget(m_welcome);
}

void MainWindow::showEditor() { m_stack->setCurrentWidget(m_editor); }

void MainWindow::openPhotos(const QStringList& photos) {
    if (photos.isEmpty()) return;
    m_tray->addPhotos(photos);
    openTrayPhoto(photos.first());
}

void MainWindow::openTrayPhoto(const QString& photo) {
    if (photo.isEmpty()) return;
    if (!m_trayPhoto.isEmpty() && m_trayPhoto != photo && m_model->isDirty()) saveTrayDesign();
    const TrayPaths p = trayPaths(photo);
    Document d;
    QString err;
    if (auto loaded = QFileInfo::exists(p.designFile) ? loadDocument(p.designFile, &err) : std::nullopt) d = *loaded;
    else d = photoDecorDocument(photo);
    d.filePath = p.designFile;
    m_trayPhoto = photo;
    setDocument(d);
    m_tray->addPhotos({photo});
    m_tray->setCurrentPhoto(photo);
}

bool MainWindow::saveTrayDesign() {
    if (m_trayPhoto.isEmpty()) return false;
    const TrayPaths p = trayPaths(m_trayPhoto);
    QDir().mkpath(p.folder);
    Document d = m_model->doc();
    QString err;
    if (!saveDocument(d, p.designFile, &err)) {
        showToast(m_stack, QStringLiteral("Không lưu được thiết kế: %1").arg(err), ToastKind::Error, 6000);
        return false;
    }
    m_model->setFilePath(p.designFile);
    m_model->markSaved();
    m_tray->refreshStatus(m_trayPhoto);
    updateTitle();
    return true;
}

void MainWindow::saveAndNext() {
    if (m_trayPhoto.isEmpty()) {
        save();
        return;
    }
    if (!saveTrayDesign()) return;
    const QString done = m_trayPhoto;
    m_exports->enqueue(done, m_model->doc());
    showToast(m_stack, QStringLiteral("Đang xuất %1 (chạy nền)…").arg(QFileInfo(trayPaths(done).exportFile).fileName()));
    const QString next = m_tray->nextAfter(done);
    if (!next.isEmpty() && next != done) openTrayPhoto(next);
    else showToast(m_stack, QStringLiteral("Đã decor xong tất cả ảnh trong khay"), ToastKind::Success);
}

void MainWindow::syncTo(const QStringList& photos) {
    if (m_trayPhoto.isEmpty() || photos.isEmpty()) return;
    saveTrayDesign();
    const Document source = m_model->doc();
    int n = 0;
    for (const QString& photo : photos) {
        if (photo == m_trayPhoto) continue;
        const TrayPaths p = trayPaths(photo);
        Document base;
        QString err;
        if (auto loaded = QFileInfo::exists(p.designFile) ? loadDocument(p.designFile, &err) : std::nullopt) base = *loaded;
        else base = photoDecorDocument(photo);
        Document out = syncDecor(source, base);
        QDir().mkpath(p.folder);
        if (!saveDocument(out, p.designFile, &err)) continue;
        m_exports->enqueue(photo, out);
        m_tray->refreshStatus(photo);
        ++n;
    }
    showToast(m_stack, QStringLiteral("Đã đồng bộ decor cho %1 ảnh · đang xuất chạy nền").arg(n), ToastKind::Success);
}

void MainWindow::buildMenus() {
    auto act = [this](QMenu* m, const QString& text, const QKeySequence& ks, auto fn) {
        QAction* a = m->addAction(text);
        if (!ks.isEmpty()) a->setShortcut(ks);
        connect(a, &QAction::triggered, this, fn);
        return a;
    };
    QMenu* file = menuBar()->addMenu(QStringLiteral("&Tệp"));
    QAction* aNew = act(file, QStringLiteral("Mới…"), QKeySequence::New, [this] { if (maybeSave()) newDocument(); });
    QAction* aOpen = act(file, QStringLiteral("Mở…"), QKeySequence::Open, [this] {
        if (!maybeSave()) return;
        const QString f = QFileDialog::getOpenFileName(this, QStringLiteral("Mở thiết kế"), QSettings().value("lastDir").toString(), QStringLiteral("Thiết kế NI Editor (*.nidesign)"));
        if (!f.isEmpty()) openFile(f);
    });
    QMenu* recent = file->addMenu(QStringLiteral("Mở gần đây"));
    connect(recent, &QMenu::aboutToShow, this, [this, recent] {
        recent->clear();
        for (const QString& f : QSettings().value("recentFiles").toStringList())
            connect(recent->addAction(QFileInfo(f).fileName()), &QAction::triggered, this, [this, f] { if (maybeSave()) openFile(f); });
    });
    QAction* aSave = act(file, QStringLiteral("Lưu"), QKeySequence::Save, [this] { save(); });
    act(file, QStringLiteral("Lưu thành…"), QKeySequence::SaveAs, [this] { saveAs(); });
    file->addSeparator();
    QAction* aExport = act(file, QStringLiteral("Xuất file…"), QKeySequence(Qt::CTRL | Qt::Key_E), [this] { exportFile(); });
    act(file, QStringLiteral("Xuất nhiều thiết kế…"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_E), [this] { exportManyDesigns(); });
    act(file, QStringLiteral("Lưu trang thành mẫu…"), {}, [this] { savePageAsTemplate(); });
    file->addSeparator();
    act(file, QStringLiteral("Thoát"), QKeySequence::Quit, [this] { close(); });

    QMenu* edit = menuBar()->addMenu(QStringLiteral("&Sửa"));
    QAction* aUndo = act(edit, QStringLiteral("Hoàn tác"), QKeySequence::Undo, [this] { m_model->undoStack()->undo(); });
    QAction* aRedo = act(edit, QStringLiteral("Làm lại"), QKeySequence::Redo, [this] { m_model->undoStack()->redo(); });
    for (QAction* a : {aUndo, aRedo}) a->setShortcutContext(Qt::WidgetWithChildrenShortcut);
    act(edit, QStringLiteral("Thêm ảnh…"), {}, [this] {
        const QStringList fs = QFileDialog::getOpenFileNames(this, QStringLiteral("Thêm ảnh"), QSettings().value("lastImageDir").toString(), kImageFilter);
        if (fs.isEmpty()) return;
        QSettings().setValue("lastImageDir", QFileInfo(fs.first()).absolutePath());
        QVector<Element> add;
        const QSizeF c = m_model->doc().canvasSizeMm();
        QPointF at(c.width() / 2, c.height() / 2);
        for (const QString& p : fs) {
            const ImageInfo inf = m_prov->info(p);
            if (!inf.exists) continue;
            const double w = c.width() / 3, h = w * inf.sizePx.height() / std::max(1, inf.sizePx.width());
            Element e;
            e.id = newId();
            e.kind = ElementKind::Image;
            e.rectMm = QRectF(at - QPointF(w / 2, h / 2), QSizeF(w, h));
            ImageElement ie;
            ie.path = p;
            ie.crop = autoFill(inf.sizePx, e.rectMm.size(), QPointF(0.5, 0.5));
            e.data = ie;
            add << e;
            at += QPointF(8, 8);
        }
        m_canvas->selectIds(addElements(*m_model, currentPage(), add, QStringLiteral("Thêm ảnh")));
    });
    act(edit, QStringLiteral("Thêm chữ"), QKeySequence(Qt::CTRL | Qt::Key_T), [this] {
        const QSizeF c = m_model->doc().canvasSizeMm();
        Element e;
        e.id = newId();
        e.kind = ElementKind::Text;
        e.rectMm = QRectF(c.width() * 0.2, c.height() * 0.42, c.width() * 0.6, c.height() * 0.16);
        TextElement t;
        t.text = QStringLiteral("{{bride}} & {{groom}}");
        t.style.family = "Great Vibes";
        t.style.sizePt = std::max(12.0, c.height() * 0.08 / ptToMm(1));
        t.style.color = QColor("#3A2E2A");
        t.style.fitToBox = true;
        e.data = t;
        m_canvas->selectIds({addElement(*m_model, currentPage(), e)});
    });

    QMenu* design = menuBar()->addMenu(QStringLiteral("&Thiết kế"));
    act(design, QStringLiteral("Thông tin cặp đôi…"), QKeySequence(Qt::CTRL | Qt::Key_I), [this] {
        CoupleInfoDialog d(m_model->doc().couple, this);
        if (d.exec() == QDialog::Accepted) setCoupleInfo(d.info());
    });
    act(design, QStringLiteral("Tự dàn album…"), {}, [this] {
        if (m_model->doc().settings.kind != DocKind::Album) {
            QMessageBox::information(this, QStringLiteral("Tự dàn album"), QStringLiteral("Chức năng này dành cho thiết kế Album."));
            return;
        }
        const QStringList fs = QFileDialog::getOpenFileNames(this, QStringLiteral("Chọn ảnh cho album"), QSettings().value("lastImageDir").toString(), kImageFilter);
        if (fs.isEmpty()) return;
        QSettings().setValue("lastImageDir", QFileInfo(fs.first()).absolutePath());
        openAutoAlbum(fs);
    });
    act(design, QStringLiteral("Logo studio…"), {}, [this] {
        LogoDialog d(m_model->doc().logo, this);
        if (d.exec() == QDialog::Accepted) {
            const LogoSettings s = d.settings();
            m_model->editDocument([&](Document& doc) { doc.logo = s; }, QStringLiteral("Logo"));
        }
    });

    QMenu* view = menuBar()->addMenu(QStringLiteral("&Xem"));
    act(view, QStringLiteral("Vừa màn hình"), QKeySequence(Qt::CTRL | Qt::Key_0), [this] { m_canvas->zoomToFit(); });
    act(view, QStringLiteral("100%"), QKeySequence(Qt::CTRL | Qt::Key_1), [this] { m_canvas->setZoom(logicalDpiX() / 25.4); });
    QAction* bleed = view->addAction(QStringLiteral("Hiện lề xén"));
    bleed->setCheckable(true);
    bleed->setChecked(true);
    connect(bleed, &QAction::toggled, m_canvas, &CanvasView::setShowBleed);
    QAction* safe = view->addAction(QStringLiteral("Hiện vùng an toàn"));
    safe->setCheckable(true);
    safe->setChecked(true);
    connect(safe, &QAction::toggled, m_canvas, &CanvasView::setShowSafeArea);
    view->addMenu(m_gridMenu);
    view->addSeparator();
    QAction* focus = act(view, QStringLiteral("Xem toàn màn hình"), QKeySequence(Qt::Key_F11), [this] { setFocusMode(!m_focusMode); });
    Q_UNUSED(focus);
    auto* fKey = new QShortcut(QKeySequence(Qt::Key_F), m_canvas, [this] { setFocusMode(!m_focusMode); });
    fKey->setContext(Qt::WidgetShortcut);
    m_exitFocus = new QShortcut(QKeySequence(Qt::Key_Escape), this, [this] { setFocusMode(false); });
    m_exitFocus->setEnabled(false);
    QAction* gpu = view->addAction(QStringLiteral("Vẽ bằng card đồ hoạ (GPU)"));
    gpu->setCheckable(true);
    gpu->setChecked(QSettings().value("view/gpuCanvas", true).toBool());
    connect(gpu, &QAction::toggled, this, [this](bool on) {
        QSettings().setValue("view/gpuCanvas", on);
        showToast(m_stack, QStringLiteral("Khởi động lại NI Editor để áp dụng."));
    });

    QMenu* help = menuBar()->addMenu(QStringLiteral("&Trợ giúp"));
    QAction* palette = act(help, QStringLiteral("Tìm lệnh / mẫu…"), QKeySequence(Qt::CTRL | Qt::Key_K), [this] { openCommandPalette(); });
    palette->setObjectName("paletteAction");
    QAction* keys = act(help, QStringLiteral("Bảng phím tắt"), QKeySequence(Qt::CTRL | Qt::Key_Slash), [this] { ShortcutsDialog(this).exec(); });
    keys->setObjectName("shortcutsAction");

    QMenu* settings = menuBar()->addMenu(QStringLiteral("&Cài đặt"));
    act(settings, QStringLiteral("Profile màu màn hình…"), {}, [this] {
        const QString f = QFileDialog::getOpenFileName(this, QStringLiteral("Chọn profile ICC của màn hình (để trống để dùng của hệ thống)"), QString(), QStringLiteral("ICC (*.icc *.icm)"));
        QSettings().setValue("display/iccPath", f);
        QMessageBox::information(this, QStringLiteral("Profile màn hình"), QStringLiteral("Khởi động lại NI Editor để áp dụng."));
    });

    QAction* aNext = file->addAction(QStringLiteral("Lưu && ảnh tiếp"));
    aNext->setShortcuts({QKeySequence(Qt::CTRL | Qt::Key_Return), QKeySequence(Qt::CTRL | Qt::Key_Enter)});
    connect(aNext, &QAction::triggered, this, &MainWindow::saveAndNext);
    addAction(aNext);
    Q_UNUSED(aNew);
    Q_UNUSED(aOpen);
    Q_UNUSED(aSave);
    Q_UNUSED(aExport);
}

void MainWindow::attachModel() {
    m_canvas->setModel(m_model.get());
    m_props->setModel(m_model.get());
    m_layers->setModel(m_model.get());
    m_strip->setModel(m_model.get());
    m_floatBar->setModel(m_model.get());
    connect(m_model->undoStack(), &QUndoStack::cleanChanged, this, &MainWindow::updateTitle);
    auto updateBottom = [this] {
        const bool tray = m_model->doc().settings.kind == DocKind::PhotoDecor && !m_trayPhoto.isEmpty();
        const bool pages = m_model->doc().settings.kind == DocKind::Album || m_model->doc().pages.size() > 1;
        m_bottom->setCurrentWidget(tray ? static_cast<QWidget*>(m_tray) : m_strip);
        m_bottom->setVisible(tray || pages);
    };
    connect(m_model.get(), &DocumentModel::documentChanged, this, updateBottom);
    updateBottom();
    const bool album = m_model->doc().settings.kind == DocKind::Album;
    if (auto* b = m_rail->button(5)) b->setVisible(album);
    auto refreshPool = [this] { m_pool->setDocument(m_model->doc()); };
    connect(m_model.get(), &DocumentModel::documentChanged, this, refreshPool);
    connect(m_model.get(), &DocumentModel::pageChanged, this, refreshPool);
    refreshPool();
    auto refreshSuggestions = [this] { if (!m_focusMode) m_suggest->setPage(m_model->doc(), currentPage()); };
    connect(m_model.get(), &DocumentModel::pageChanged, this, [this, refreshSuggestions](int p) { if (p == currentPage()) refreshSuggestions(); });
    connect(m_model.get(), &DocumentModel::documentChanged, this, refreshSuggestions);
    refreshSuggestions();
    showLeftPanel(m_model->doc().settings.kind == DocKind::PhotoDecor ? 1 : 0);  // decor on a photo starts with text
    const QSizeF canvas = m_model->doc().canvasSizeMm();
    m_browser->setDocumentShape(canvas.width() / canvas.height(), m_model->doc().settings.spread);
    setPage(0);
    QTimer::singleShot(0, m_canvas, &CanvasView::zoomToFit);
    updateTitle();
}

void MainWindow::setDocument(const Document& d) {
    if (d.settings.kind != DocKind::PhotoDecor || d.filePath.isEmpty() || !d.filePath.contains(kDecorFolderName)) m_trayPhoto.clear();
    if (m_model) {
        m_model->undoStack()->disconnect(this);
        m_model->disconnect(this);
    }
    auto old = std::move(m_model);
    m_model = std::make_unique<DocumentModel>(d);
    attachModel();
    showEditor();
}

int MainWindow::currentPage() const { return m_canvas->page(); }

void MainWindow::setPage(int page) {
    m_canvas->setPage(page);
    m_suggest->setPage(m_model->doc(), page);
    m_strip->setCurrentPage(page);
    m_layers->setPage(page);
    m_props->setSelection(page, {});
}

void MainWindow::updateTitle() {
    const QString name = !m_trayPhoto.isEmpty() ? QFileInfo(m_trayPhoto).fileName()
                         : m_model->doc().filePath.isEmpty() ? QStringLiteral("Thiết kế mới") : QFileInfo(m_model->doc().filePath).completeBaseName();
    setWindowTitle(QStringLiteral("%1%2 — NI Editor").arg(name, m_model->isDirty() ? "*" : ""));
    if (m_docTitle) m_docTitle->setText(name);
    if (m_saveState) m_saveState->setText(m_model->isDirty() ? QStringLiteral("● Chưa lưu") : QStringLiteral("Đã lưu"));
}

bool MainWindow::newDocument(const QString& preset) {
    if (!maybeSave()) return false;
    NewDocumentDialog dlg(this);
    if (preset == "collage") dlg.selectCollage("collage-30x30");
    else if (preset == "social") dlg.selectSocial("social-4x5");
    else if (preset == "album-25x30") dlg.selectAlbum("25x30", true, true, 10);
    else if (preset == "album-30x40") dlg.selectAlbum("30x40", true, true, 10);
    else if (preset == "album-25x35") dlg.selectAlbum("25x35", true, true, 10);
    else if (preset == "custom") dlg.selectCustom(QSizeF(20, 30), 300, 3, 1);
    if (dlg.exec() != QDialog::Accepted) return false;
    setDocument(dlg.document());
    return true;
}

bool MainWindow::newDocument() {
    NewDocumentDialog dlg(this);
    if (dlg.exec() != QDialog::Accepted) return false;
    setDocument(dlg.document());
    if (m_model->doc().settings.kind == DocKind::PhotoDecor) {
        // Fill the base photo and suggest a text decor in the lower third.
        const Element& base = m_model->doc().pages[0].elements.first();
        const auto& ie = std::get<ImageElement>(base.data);
        const ImageInfo inf = m_prov->info(ie.path);
        if (inf.exists) setImagePath(*m_model, 0, base.id, ie.path, autoFill(inf.sizePx, base.rectMm.size(), QPointF(0.5, 0.5)));
        m_model->markSaved();
    }
    return true;
}

bool MainWindow::openFile(const QString& path) {
    QString err;
    auto d = loadDocument(path, &err);
    if (!d) {
        QMessageBox::warning(this, QStringLiteral("Không mở được"), err);
        return false;
    }
    setDocument(*d);
    addRecentFile(path);
    QSettings().setValue("lastDir", QFileInfo(path).absolutePath());
    showRelinkIfNeeded();
    return true;
}

void MainWindow::showRelinkIfNeeded() {
    if (missingImages(m_model->doc()).isEmpty()) return;
    auto* dlg = new RelinkDialog(m_model.get(), this);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->open();
}

bool MainWindow::saveTo(const QString& path) {
    Document d = m_model->doc();
    QString err;
    if (!saveDocument(d, path, &err)) {
        QMessageBox::warning(this, QStringLiteral("Không lưu được"), err);
        return false;
    }
    m_model->setFilePath(d.filePath);
    m_model->markSaved();
    QFile::remove(autosavePath());  // a stale autosave must never be offered over a newer saved file
    QFile::remove(autosavePath() + ".path");
    updateTitle();
    return true;
}

bool MainWindow::save() { return m_model->doc().filePath.isEmpty() ? saveAs() : saveTo(m_model->doc().filePath); }

bool MainWindow::saveAs() {
    QString f = QFileDialog::getSaveFileName(this, QStringLiteral("Lưu thiết kế"), QSettings().value("lastDir").toString(), QStringLiteral("Thiết kế NI Editor (*.nidesign)"));
    if (f.isEmpty()) return false;
    if (!f.endsWith(".nidesign")) f += ".nidesign";
    return saveTo(f);
}

bool MainWindow::maybeSave() {
    if (!m_model->isDirty()) return true;
    if (!m_trayPhoto.isEmpty()) return saveTrayDesign();  // tray designs save silently, like a photo editor
    const auto r = QMessageBox::question(this, QStringLiteral("Lưu thay đổi?"), QStringLiteral("Thiết kế có thay đổi chưa lưu. Lưu trước khi tiếp tục?"),
                                         QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
    if (r == QMessageBox::Save) return save();
    return r == QMessageBox::Discard;
}

void MainWindow::closeEvent(QCloseEvent* ev) {
    if (maybeSave()) ev->accept();
    else ev->ignore();
}

void MainWindow::setCoupleInfo(const CoupleInfo& c) {
    m_model->editDocument([&](Document& d) { d.couple = c; }, QStringLiteral("Thông tin cặp đôi"));
}

void MainWindow::applyTemplateToPage(const QString& id) {
    const Template* t = m_lib.byId(id);
    if (!t) return;
    if (t->kind == "text") {
        insertTextDecor(id);
        return;
    }
    const int page = currentPage();
    QStringList imgs;
    for (const auto& e : m_model->doc().pages[page].elements)
        if (auto* im = std::get_if<ImageElement>(&e.data))
            if (!im->path.isEmpty()) imgs << im->path;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const DocSettings s = m_model->doc().settings;
    m_model->editPage(page, [&](Page& p) { applyTemplate(p, s, *t, imgs, *m_prov, &sharedFaceDetector()); }, QStringLiteral("Áp dụng mẫu"));
    QApplication::restoreOverrideCursor();
}

void MainWindow::insertDecoration(const QString& svgId) {
    double aspect = 1.0;
    QFile f(ni::assetsDir() + "/decorations/index.json");
    if (f.open(QIODevice::ReadOnly))
        for (const auto& v : QJsonDocument::fromJson(f.readAll()).array())
            if (v.toObject()["id"].toString() == svgId) aspect = v.toObject()["aspect"].toDouble(1.0);
    const QSizeF c = m_model->doc().canvasSizeMm();
    const double pageW = m_model->doc().settings.spread ? c.width() / 2 : c.width();
    double w = pageW * (aspect > 4 ? 0.4 : 0.3), h = w / aspect;
    if (h > c.height() * 0.4) { h = c.height() * 0.4; w = h * aspect; }
    const QPointF centre(m_model->doc().settings.spread ? pageW * 1.5 : c.width() / 2, c.height() / 2);
    Element e;
    e.id = newId();
    e.kind = ElementKind::Decoration;
    e.rectMm = QRectF(centre - QPointF(w / 2, h / 2), QSizeF(w, h));
    e.data = DecorationElement{svgId, m_model->doc().settings.kind == DocKind::PhotoDecor ? QColor(Qt::white) : QColor("#3A2E2A")};
    m_canvas->selectIds({addElement(*m_model, currentPage(), e)});
}

void MainWindow::previewTemplate(const QString& id) {
    const Template* t = m_lib.byId(id);
    if (!t || m_model->doc().pages.isEmpty()) return;
    Document temp = m_model->doc();
    const int page = currentPage();
    if (t->kind == "text") {
        const QSizeF c = temp.canvasSizeMm();
        const double pageW = temp.settings.spread ? c.width() / 2 : c.width();
        double w = pageW * 0.6, h = w / t->aspect;
        if (h > c.height() * 0.5) { h = c.height() * 0.5; w = h * t->aspect; }
        const QPointF centre(temp.settings.spread ? pageW * 1.5 : c.width() / 2, c.height() * 0.7);
        temp.pages[page].elements += placeTextDecor(*t, QRectF(centre - QPointF(w / 2, h / 2), QSizeF(w, h)), c.height());
    } else {
        QStringList imgs;
        for (const auto& e : temp.pages[page].elements)
            if (auto* im = std::get_if<ImageElement>(&e.data); im && !im->path.isEmpty()) imgs << im->path;
        applyTemplate(temp.pages[page], temp.settings, *t, imgs, *m_prov, nullptr);  // no face detection: keep hover snappy
    }
    RenderOptions o;
    o.preview = true;
    o.includeBleed = false;
    o.drawLogo = true;
    const QSizeF c = temp.canvasSizeMm();
    const double targetPx = std::max(400.0, m_canvas->viewport()->width() * devicePixelRatioF());
    o.dpi = std::clamp(int(targetPx / (c.width() / 25.4)), 30, 300);
    m_canvas->setPreview(renderPage(temp, page, *m_prov, o));
}

void MainWindow::clearTemplatePreview() { m_canvas->clearPreview(); }

void MainWindow::insertTextDecor(const QString& id, std::optional<QPointF> pos) {
    const Template* t = m_lib.byId(id);
    if (!t || t->kind != "text") return;
    const QSizeF c = m_model->doc().canvasSizeMm();
    const double pageW = m_model->doc().settings.spread ? c.width() / 2 : c.width();
    double w = pageW * 0.6, h = w / t->aspect;
    if (h > c.height() * 0.5) { h = c.height() * 0.5; w = h * t->aspect; }
    const QPointF center = pos.value_or(QPointF(m_model->doc().settings.spread ? pageW * 1.5 : c.width() / 2, c.height() * 0.7));
    const auto els = placeTextDecor(*t, QRectF(center - QPointF(w / 2, h / 2), QSizeF(w, h)), c.height());
    m_canvas->selectIds(addElements(*m_model, currentPage(), els, QStringLiteral("Thêm chữ decor")));
}

void MainWindow::openAutoAlbum(const QStringList& photos) {
    if (m_model->doc().settings.kind != DocKind::Album || photos.isEmpty()) return;
    AutoAlbumDialog dlg(&m_lib, m_model->doc().settings, m_prov.get(), this);
    dlg.loadPhotos(photos);
    if (dlg.exec() != QDialog::Accepted || dlg.plan().spreads.isEmpty()) return;
    applyAlbumPlan(dlg.plan(), dlg.appendMode());
}

void MainWindow::applyAlbumPlan(const AlbumPlan& plan, bool append) {
    const DocSettings s = m_model->doc().settings;
    QProgressDialog progress(QStringLiteral("Đang dàn album…"), QString(), 0, int(plan.spreads.size()), this);
    progress.setWindowModality(Qt::WindowModal);
    progress.setMinimumDuration(400);
    QVector<Page> pages;
    for (int i = 0; i < plan.spreads.size(); ++i) {
        progress.setValue(i);
        Page p;
        p.id = newId();
        if (const Template* t = m_lib.byId(plan.spreads[i].templateId)) applyTemplate(p, s, *t, plan.spreads[i].images, *m_prov, &sharedFaceDetector());
        pages << p;
    }
    progress.setValue(int(plan.spreads.size()));
    const int first = append ? int(m_model->doc().pages.size()) : 0;
    QStringList used;
    for (const auto& sp : plan.spreads) used += sp.images;
    m_model->editDocument([&](Document& d) {
        if (append) d.pages += pages;
        else d.pages = pages;
        for (const QString& f : used)
            if (!d.photoPool.contains(f)) d.photoPool << f;
    }, append ? QStringLiteral("Thêm tờ vào album") : QStringLiteral("Dàn album"));
    setPage(first);
    showToast(m_stack, QStringLiteral("Đã %1 %2 tờ · %3 chương").arg(append ? QStringLiteral("thêm") : QStringLiteral("dàn")).arg(pages.size()).arg(plan.chapters.size()),
              ToastKind::Success);
}

void MainWindow::autoLayoutAlbum(const QStringList& paths) {  // non-interactive: default story options
    QVector<AlbumPhoto> photos;
    for (const QString& p : paths)
        if (QFileInfo::exists(p)) photos << loadAlbumPhoto(p);
    const AlbumPlan plan = planAlbumSmart(photos, m_lib, m_model->doc().settings, {});
    if (!plan.spreads.isEmpty()) applyAlbumPlan(plan, false);
}

void MainWindow::openCropTool(const QString& id) {
    const int page = currentPage();
    for (const auto& e : m_model->doc().pages[page].elements) {
        if (e.id != id || e.kind != ElementKind::Image) continue;
        const auto& ie = std::get<ImageElement>(e.data);
        if (ie.path.isEmpty()) return;
        CropToolDialog dlg(ie, e.rectMm.size(), m_prov.get(), this);
        if (dlg.exec() == QDialog::Accepted) applyCropTool(*m_model, page, id, dlg, *m_prov, m_model->doc().settings.kind);
        return;
    }
}

void MainWindow::replaceImage(const QString& id) {
    const QString f = QFileDialog::getOpenFileName(this, QStringLiteral("Chọn ảnh"), QSettings().value("lastImageDir").toString(), kImageFilter);
    if (f.isEmpty()) return;
    QSettings().setValue("lastImageDir", QFileInfo(f).absolutePath());
    for (const auto& e : m_model->doc().pages[currentPage()].elements)
        if (e.id == id) {
            const ImageInfo inf = m_prov->info(f);
            if (inf.exists) setImagePath(*m_model, currentPage(), id, f, autoFill(inf.sizePx, e.rectMm.size(), m_canvas->focusFor(f)));
        }
}

void MainWindow::chooseBlurredBackground() {
    const QString f = QFileDialog::getOpenFileName(this, QStringLiteral("Chọn ảnh làm nền mờ"), QSettings().value("lastImageDir").toString(), kImageFilter);
    if (f.isEmpty()) return;
    Background b;
    b.kind = Background::BlurredImage;
    b.imagePath = f;
    setBackground(*m_model, currentPage(), b);
}

void MainWindow::savePageAsTemplate() {
    bool ok = false;
    const QString name = QInputDialog::getText(this, QStringLiteral("Lưu trang thành mẫu"), QStringLiteral("Tên mẫu:"), QLineEdit::Normal, QString(), &ok);
    if (!ok || name.trimmed().isEmpty()) return;
    const Template t = templateFromPage(m_model->doc().pages[currentPage()], m_model->doc().settings, name.trimmed());
    QString err;
    if (!saveUserTemplate(t, &err)) {
        QMessageBox::warning(this, QStringLiteral("Không lưu được mẫu"), err);
        return;
    }
    m_lib.add(t);
    m_browser->reload();
    m_browser->showKind("user");
}

void MainWindow::exportFile() {
    ExportDialog dlg(m_model->doc(), currentPage(), this);
    if (dlg.exec() != QDialog::Accepted) return;
    const ExportSettings s = dlg.settings();
    const Document doc = m_model->doc();
    QProgressDialog progress(QStringLiteral("Đang xuất…"), QStringLiteral("Hủy"), 0, 100, this);
    progress.setWindowModality(Qt::WindowModal);
    progress.setMinimumDuration(0);
    std::atomic<bool> cancel{false};
    std::atomic<int> done{0}, total{1};
    ExportResult result;
    QThread* worker = QThread::create([&] {
        result = exportDocument(doc, s, *m_prov, *m_fonts, [&](int d, int t) { done = d; total = t; return !cancel.load(); });
    });
    QEventLoop loop;
    connect(worker, &QThread::finished, &loop, &QEventLoop::quit);
    QTimer tick;
    connect(&tick, &QTimer::timeout, this, [&] {
        progress.setMaximum(total);
        progress.setValue(done);
        if (progress.wasCanceled()) cancel = true;
    });
    tick.start(100);
    worker->start();
    loop.exec();
    worker->wait();
    delete worker;
    progress.close();
    if (!result.ok) {
        if (!result.missingImages.isEmpty()) {
            QMessageBox box(QMessageBox::Warning, QStringLiteral("Chưa xuất được"), result.error, QMessageBox::Close, this);
            QPushButton* relink = box.addButton(QStringLiteral("Liên kết lại…"), QMessageBox::ActionRole);
            box.exec();
            if (box.clickedButton() == static_cast<QAbstractButton*>(relink)) showRelinkIfNeeded();
        } else if (!cancel) {
            QMessageBox::warning(this, QStringLiteral("Chưa xuất được"), result.error);
        }
        return;
    }
    QMessageBox box(QMessageBox::Information, QStringLiteral("Đã xuất xong"), QStringLiteral("Đã xuất %1 tệp vào:\n%2").arg(result.files.size()).arg(s.outputDir),
                    QMessageBox::Ok, this);
    QPushButton* openDir = box.addButton(QStringLiteral("Mở thư mục"), QMessageBox::ActionRole);
    box.exec();
    if (box.clickedButton() == static_cast<QAbstractButton*>(openDir)) QDesktopServices::openUrl(QUrl::fromLocalFile(s.outputDir));
}

void MainWindow::exportManyDesigns() {
    QStringList start;
    const QString current = m_model->doc().filePath;
    if (!current.isEmpty() && !m_model->isDirty() && !isWelcomeVisible()) start << current;  // the saved file is what gets exported
    BatchExportDialog dlg(start, this);
    if (dlg.exec() != QDialog::Accepted) return;
    const QStringList designs = dlg.designs();
    const auto format = dlg.format();
    const QString outDir = dlg.outputDir();
    QProgressDialog progress(QStringLiteral("Đang xuất %1 thiết kế…").arg(designs.size()), QStringLiteral("Hủy"), 0, 100, this);
    progress.setWindowModality(Qt::WindowModal);
    progress.setMinimumDuration(0);
    std::atomic<bool> cancel{false};
    std::atomic<int> done{0}, total{1};
    QVector<DesignExport> items;
    QThread* worker = QThread::create([&] {
        items = exportDesigns(designs, outDir, format, *m_prov, *m_fonts, [&](int d, int t) { done = d; total = std::max(1, t); return !cancel.load(); });
    });
    QEventLoop loop;
    connect(worker, &QThread::finished, &loop, &QEventLoop::quit);
    QTimer tick;
    connect(&tick, &QTimer::timeout, this, [&] {
        progress.setMaximum(total);
        progress.setValue(done);
        if (progress.wasCanceled()) cancel = true;
    });
    tick.start(100);
    worker->start();
    loop.exec();
    worker->wait();
    delete worker;
    progress.close();
    int ok = 0, files = 0;
    QStringList failed;
    for (const auto& it : items) {
        if (it.ok) {
            ++ok;
            files += int(it.files.size());
        } else if (!cancel || !it.error.isEmpty()) {
            failed << QStringLiteral("• %1: %2").arg(QFileInfo(it.design).completeBaseName(), it.error.isEmpty() ? QStringLiteral("chưa xuất") : it.error);
        }
    }
    QString text = QStringLiteral("Đã xuất %1/%2 thiết kế (%3 tệp) vào:\n%4").arg(ok).arg(items.size()).arg(files).arg(outDir);
    if (!failed.isEmpty()) text += QStringLiteral("\n\nChưa xuất được:\n") + failed.join('\n');
    QMessageBox box(failed.isEmpty() ? QMessageBox::Information : QMessageBox::Warning, QStringLiteral("Xuất nhiều thiết kế"), text, QMessageBox::Ok, this);
    QPushButton* openDir = ok > 0 ? box.addButton(QStringLiteral("Mở thư mục"), QMessageBox::ActionRole) : nullptr;
    box.exec();
    if (openDir && box.clickedButton() == static_cast<QAbstractButton*>(openDir)) QDesktopServices::openUrl(QUrl::fromLocalFile(outDir));
}

QString MainWindow::autosavePath() const { return autosaveDir() + "/session-" + m_sessionId + ".nidesign"; }

void MainWindow::autosave() {
    if (!m_model->isDirty()) return;
    QDir().mkpath(autosaveDir());
    Document d = m_model->doc();
    const QString original = d.filePath;
    QString err;
    if (saveDocument(d, autosavePath(), &err)) {
        QFile f(autosavePath() + ".path");
        if (f.open(QIODevice::WriteOnly)) f.write(original.toUtf8());
    }
}

bool MainWindow::checkAutosaveRecovery() {
    // Only sessions whose lock is stale (the app crashed) are candidates; running instances keep their own files.
    QStringList stale;
    QString newest;
    for (const QFileInfo& fi : QDir(autosaveDir()).entryInfoList({"session-*.nidesign"}, QDir::Files, QDir::Time)) {
        if (fi.absoluteFilePath() == QFileInfo(autosavePath()).absoluteFilePath()) continue;
        QLockFile lock(fi.absolutePath() + "/" + fi.completeBaseName() + ".lock");
        if (!lock.tryLock(0)) continue;
        lock.unlock();
        stale << fi.absoluteFilePath();
        if (newest.isEmpty()) newest = fi.absoluteFilePath();
    }
    auto cleanup = [&] {
        for (const QString& f : stale) {
            QFile::remove(f);
            QFile::remove(f + ".path");
            QFile::remove(QFileInfo(f).absolutePath() + "/" + QFileInfo(f).completeBaseName() + ".lock");
        }
    };
    if (newest.isEmpty()) return false;
    if (QMessageBox::question(this, QStringLiteral("Khôi phục"), QStringLiteral("NI Editor đã đóng bất thường lần trước. Mở lại bản lưu tự động?")) != QMessageBox::Yes) {
        cleanup();
        return false;
    }
    QString err;
    auto d = loadDocument(newest, &err);
    QFile f(newest + ".path");
    const QString original = f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
    cleanup();
    if (!d) return false;
    d->filePath = original;
    setDocument(*d);
    m_model->editDocument([](Document&) {}, QStringLiteral("Khôi phục"));  // mark dirty so the user saves it
    return true;
}

}  // namespace ni
