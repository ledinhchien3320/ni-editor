#include "main_window.h"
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
#include <QSettings>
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
    // Clean exit: this session's autosave is no longer needed (other running sessions keep theirs).
    QFile::remove(autosavePath());
    QFile::remove(autosavePath() + ".path");
    if (m_sessionLock) m_sessionLock->unlock();
}

void MainWindow::buildUi() {
    m_canvas = new CanvasView(m_model.get(), m_prov.get(), m_fonts);
    setCentralWidget(m_canvas);
    m_browser = new TemplateBrowser(&m_lib, m_prov.get());
    auto* left = new QDockWidget(QStringLiteral("Mẫu thiết kế"), this);
    left->setObjectName("templatesDock");
    left->setWidget(m_browser);
    left->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable);
    left->setMinimumWidth(360);
    addDockWidget(Qt::LeftDockWidgetArea, left);
    m_props = new PropertiesPanel(m_model.get(), m_fonts, m_prov.get());
    auto* right = new QDockWidget(QStringLiteral("Thuộc tính"), this);
    right->setObjectName("propsDock");
    right->setWidget(m_props);
    right->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable);
    addDockWidget(Qt::RightDockWidgetArea, right);
    m_strip = new PageStrip(m_model.get(), m_prov.get());
    auto* bottom = new QDockWidget(QStringLiteral("Trang"), this);
    bottom->setObjectName("pagesDock");
    bottom->setWidget(m_strip);
    bottom->setFeatures(QDockWidget::DockWidgetMovable);
    addDockWidget(Qt::BottomDockWidgetArea, bottom);
    m_stripDock = bottom;
    m_zoomLabel = new QLabel;
    statusBar()->addPermanentWidget(m_zoomLabel);
    statusBar()->showMessage(QStringLiteral("Kéo ảnh từ thư mục vào khung · Nhấp đúp ảnh để cắt · Ctrl + kéo để đổi chỗ ảnh · Alt khi kéo để tắt hít"));

    connect(m_canvas, &CanvasView::selectionChanged, this, [this](const QStringList& ids) { m_props->setSelection(currentPage(), ids); });
    connect(m_canvas, &CanvasView::zoomChanged, this, [this](double z) {
        const double screenPxPerMm = logicalDpiX() / 25.4;
        m_zoomLabel->setText(QStringLiteral("Thu phóng %1%").arg(qRound(z / screenPxPerMm * 100)));
    });
    connect(m_canvas, &CanvasView::templateDropped, this, [this](const QString& id, QPointF pos) { insertTextDecor(id, pos); });
    connect(m_strip, &PageStrip::pageSelected, this, &MainWindow::setPage);
    connect(m_browser, &TemplateBrowser::applyTemplate, this, &MainWindow::applyTemplateToPage);
    connect(m_browser, &TemplateBrowser::insertTextDecor, this, [this](const QString& id) { insertTextDecor(id); });
    connect(m_props, &PropertiesPanel::requestCropTool, this, &MainWindow::openCropTool);
    connect(m_props, &PropertiesPanel::requestReplaceImage, this, &MainWindow::replaceImage);
    connect(m_props, &PropertiesPanel::requestBlurredBackground, this, &MainWindow::chooseBlurredBackground);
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
        const QStringList fs = QFileDialog::getOpenFileNames(this, QStringLiteral("Chọn ảnh cho album (theo thứ tự)"), QSettings().value("lastImageDir").toString(), kImageFilter);
        if (fs.isEmpty()) return;
        if (QMessageBox::question(this, QStringLiteral("Tự dàn album"), QStringLiteral("Các trang hiện tại sẽ được thay bằng bố cục mới (có thể hoàn tác). Tiếp tục?")) != QMessageBox::Yes)
            return;
        autoLayoutAlbum(fs);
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

    QMenu* settings = menuBar()->addMenu(QStringLiteral("&Cài đặt"));
    act(settings, QStringLiteral("Profile màu màn hình…"), {}, [this] {
        const QString f = QFileDialog::getOpenFileName(this, QStringLiteral("Chọn profile ICC của màn hình (để trống để dùng của hệ thống)"), QString(), QStringLiteral("ICC (*.icc *.icm)"));
        QSettings().setValue("display/iccPath", f);
        QMessageBox::information(this, QStringLiteral("Profile màn hình"), QStringLiteral("Khởi động lại NI Editor để áp dụng."));
    });

    QToolBar* tb = addToolBar(QStringLiteral("Công cụ"));
    tb->setObjectName("mainToolbar");
    tb->setMovable(false);
    tb->setToolButtonStyle(Qt::ToolButtonTextOnly);
    for (QAction* a : {aNew, aOpen, aSave, aExport}) tb->addAction(a);
    tb->addSeparator();
    tb->addAction(aUndo);
    tb->addAction(aRedo);
}

void MainWindow::attachModel() {
    m_canvas->setModel(m_model.get());
    m_props->setModel(m_model.get());
    m_strip->setModel(m_model.get());
    connect(m_model->undoStack(), &QUndoStack::cleanChanged, this, &MainWindow::updateTitle);
    connect(m_model.get(), &DocumentModel::documentChanged, this, [this] {
        m_stripDock->setVisible(m_model->doc().settings.kind == DocKind::Album || m_model->doc().pages.size() > 1);
    });
    m_stripDock->setVisible(m_model->doc().settings.kind == DocKind::Album || m_model->doc().pages.size() > 1);
    const QString kind = m_model->doc().settings.kind == DocKind::Album ? "album" : m_model->doc().settings.kind == DocKind::Social ? "social"
                       : m_model->doc().settings.kind == DocKind::PhotoDecor ? "text" : "collage";
    m_browser->showKind(kind);
    const QSizeF canvas = m_model->doc().canvasSizeMm();
    m_browser->setDocumentShape(canvas.width() / canvas.height(), m_model->doc().settings.spread);
    setPage(0);
    QTimer::singleShot(0, m_canvas, &CanvasView::zoomToFit);
    updateTitle();
}

void MainWindow::setDocument(const Document& d) {
    auto old = std::move(m_model);
    m_model = std::make_unique<DocumentModel>(d);
    attachModel();
}

int MainWindow::currentPage() const { return m_canvas->page(); }

void MainWindow::setPage(int page) {
    m_canvas->setPage(page);
    m_strip->setCurrentPage(page);
    m_props->setSelection(page, {});
}

void MainWindow::updateTitle() {
    const QString name = m_model->doc().filePath.isEmpty() ? QStringLiteral("Thiết kế mới") : QFileInfo(m_model->doc().filePath).completeBaseName();
    setWindowTitle(QStringLiteral("%1%2 — NI Editor").arg(name, m_model->isDirty() ? "*" : ""));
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
    QSettings s;
    QStringList rec = s.value("recentFiles").toStringList();
    rec.removeAll(path);
    rec.prepend(path);
    while (rec.size() > 10) rec.removeLast();
    s.setValue("recentFiles", rec);
    s.setValue("lastDir", QFileInfo(path).absolutePath());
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

void MainWindow::autoLayoutAlbum(const QStringList& paths) {
    QVector<ImageInfo> infos;
    for (const QString& p : paths) {
        const ImageInfo inf = m_prov->info(p);
        if (inf.exists) infos << inf;
    }
    const DocSettings s = m_model->doc().settings;
    const auto plans = planAlbum(infos, m_lib, s, 4);
    if (plans.isEmpty()) return;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    QVector<Page> pages;
    for (const auto& plan : plans) {
        Page p;
        p.id = newId();
        if (const Template* t = m_lib.byId(plan.templateId)) applyTemplate(p, s, *t, plan.images, *m_prov, &sharedFaceDetector());
        pages << p;
    }
    m_model->editDocument([&](Document& d) { d.pages = pages; }, QStringLiteral("Tự dàn album"));
    QApplication::restoreOverrideCursor();
    setPage(0);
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
