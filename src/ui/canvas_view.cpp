#include "canvas_view.h"
#include "theme.h"
#include <QContextMenuEvent>
#include <QOpenGLWidget>
#include <QMenu>
#include <QGuiApplication>
#include "paths.h"
#include <QApplication>
#include <QFileInfo>
#include "paths.h"
#include <QImageReader>
#include <QKeyEvent>
#include <QPlainTextEdit>
#include <QSvgRenderer>
#include <QMimeData>
#include <QPainter>
#include <QScrollBar>
#include <QtMath>
#include "canvas_items.h"
#include "crop.h"
#include "document_json.h"
#include "text_vars.h"
#include "face_detector.h"
#include "renderer.h"

namespace ni {

namespace {
constexpr double kMinSizeMm = 2.0;

QPointF rotated(QPointF p, double deg) {
    const double r = qDegreesToRadians(deg);
    return QPointF(p.x() * std::cos(r) - p.y() * std::sin(r), p.x() * std::sin(r) + p.y() * std::cos(r));
}
Qt::Edges edgesFor(int h) {
    switch (h) {
        case 0: return Qt::LeftEdge | Qt::TopEdge;
        case 1: return Qt::TopEdge;
        case 2: return Qt::RightEdge | Qt::TopEdge;
        case 3: return Qt::RightEdge;
        case 4: return Qt::RightEdge | Qt::BottomEdge;
        case 5: return Qt::BottomEdge;
        case 6: return Qt::LeftEdge | Qt::BottomEdge;
        case 7: return Qt::LeftEdge;
    }
    return {};
}
bool isCorner(int h) { return h == 0 || h == 2 || h == 4 || h == 6; }
QString bgKey(const Page& p, QSizeF canvas, double bleed) {
    return QStringLiteral("%1|%2|%3|%4|%5|%6x%7|%8").arg(int(p.background.kind)).arg(p.background.color.name(QColor::HexArgb))
        .arg(p.background.textureId, p.background.imagePath).arg(p.background.blurRadiusMm).arg(canvas.width()).arg(canvas.height()).arg(bleed);
}
}  // namespace

CanvasView::CanvasView(DocumentModel* model, ImageProvider* prov, const FontLibrary* fonts, QWidget* parent)
    : QGraphicsView(parent), m_model(nullptr), m_prov(prov), m_fonts(fonts) {
    setScene(new QGraphicsScene(this));
    setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform | QPainter::TextAntialiasing);
    setDragMode(QGraphicsView::NoDrag);
    setAcceptDrops(true);
    viewport()->setAcceptDrops(true);
    setFocusPolicy(Qt::StrongFocus);
    setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    setViewportUpdateMode(QGraphicsView::FullViewportUpdate);
    setBackgroundBrush(QColor(58, 58, 60));
    setModel(model);
}

void CanvasView::setModel(DocumentModel* model) {
    if (m_model) disconnect(m_model, nullptr, this, nullptr);
    m_model = model;
    m_selection.clear();
    m_cropId.clear();
    clearItems();
    if (!m_model) return;
    connect(m_model, &DocumentModel::pageChanged, this, [this](int p) { if (p == m_page) rebuild(); });
    connect(m_model, &DocumentModel::documentChanged, this, [this] {
        if (m_page >= m_model->doc().pages.size()) m_page = std::max(0, int(m_model->doc().pages.size()) - 1);
        rebuild();
    });
    rebuild();
}

void CanvasView::clearItems() {
    scene()->clear();
    m_items.clear();
    m_itemKeys.clear();
}

void CanvasView::setPage(int page) {
    commitInlineEdit(true);
    clearItems();
    m_page = page;
    m_selection.clear();
    m_cropId.clear();
    rebuild();
    emit selectionChanged(m_selection);
}

QRectF CanvasView::pageRect() const {
    if (!m_model) return {};
    return QRectF(QPointF(0, 0), m_model->doc().canvasSizeMm());
}

void CanvasView::rebuild() {
    if (!m_model || m_page < 0 || m_page >= m_model->doc().pages.size()) {
        clearItems();
        return;
    }
    const Document& d = m_model->doc();
    const double b = d.settings.bleedMm;
    const QRectF pr = pageRect();
    const double margin = std::max(pr.width(), pr.height()) * 0.08;
    scene()->setSceneRect(pr.adjusted(-b - margin, -b - margin, b + margin, b + margin));
    // Reuse items whose content is unchanged (moves/rotations only update geometry) so drags stay fast.
    const QByteArray couple = (d.couple.bride + '|' + d.couple.groom + '|' + d.couple.date + '|' + d.couple.venue).toUtf8();
    QHash<QString, ElementItem*> items;
    QHash<QString, QByteArray> keys;
    int z = 0;
    for (const Element& e : d.pages[m_page].elements) {
        Element shape = e;
        shape.rectMm.moveTopLeft(QPointF(0, 0));
        shape.rotationDeg = 0;
        QByteArray key = elementKey(shape);
        if (e.kind == ElementKind::Text) key += couple;
        ElementItem* item = m_items.take(e.id);
        if (item && m_itemKeys.value(e.id) == key) {
            item->setGeometryFrom(e);
        } else {
            if (item) { scene()->removeItem(item); delete item; }
            switch (e.kind) {
                case ElementKind::Image: item = new FrameItem(e, m_prov); break;
                case ElementKind::Text: item = new TextItem(e, d.couple); break;
                case ElementKind::Decoration: item = new DecorationItem(e, ni::assetsDir()); break;
            }
            scene()->addItem(item);
        }
        item->setZValue(z++);
        items.insert(e.id, item);
        keys.insert(e.id, key);
    }
    for (ElementItem* left : std::as_const(m_items)) { scene()->removeItem(left); delete left; }
    m_items = items;
    m_itemKeys = keys;
    if (m_compare) applyCompareVisibility();
    QStringList keep;
    for (const auto& id : m_selection)
        if (m_items.contains(id)) keep << id;
    if (keep != m_selection) {
        m_selection = keep;
        emit selectionChanged(m_selection);
    }
    if (!m_cropId.isEmpty()) {
        if (auto* f = dynamic_cast<FrameItem*>(m_items.value(m_cropId))) f->setShowFullImage(true);
        else m_cropId.clear();
    }
    viewport()->update();
}

void CanvasView::selectIds(const QStringList& ids) {
    m_selection.clear();
    for (const auto& id : ids)
        if (m_items.contains(id)) m_selection << id;
    viewport()->update();
    emit selectionChanged(m_selection);
}

void CanvasView::zoomToFit() {
    if (!m_model) return;
    const double b = m_model->doc().settings.bleedMm;
    const QRectF r = pageRect().adjusted(-b, -b, b, b);
    const double m = std::max(r.width(), r.height()) * 0.04;
    fitInView(r.adjusted(-m, -m, m, m), Qt::KeepAspectRatio);
    emit zoomChanged(zoom());
}

void CanvasView::setZoom(double factor) {
    QTransform t;
    t.scale(factor, factor);
    setTransform(t);
    emit zoomChanged(zoom());
}

QGraphicsItem* CanvasView::itemFor(const QString& id) const { return m_items.value(id); }

const Element* CanvasView::element(const QString& id) const {
    if (!m_model || m_page >= m_model->doc().pages.size()) return nullptr;
    for (const auto& e : m_model->doc().pages[m_page].elements)
        if (e.id == id) return &e;
    return nullptr;
}

QString CanvasView::elementAt(QPointF s) const {
    if (!m_model || m_page >= m_model->doc().pages.size()) return {};
    const auto& els = m_model->doc().pages[m_page].elements;
    for (int i = els.size() - 1; i >= 0; --i) {
        const Element& e = els[i];
        if (e.hidden) continue;
        const QPointF local = rotated(s - e.rectMm.center(), -e.rotationDeg);
        if (QRectF(-e.rectMm.width() / 2, -e.rectMm.height() / 2, e.rectMm.width(), e.rectMm.height()).contains(local)) return e.id;
    }
    return {};
}

QVector<QPointF> CanvasView::handlePositions(const Element& e) const {
    const double w = e.rectMm.width() / 2, h = e.rectMm.height() / 2;
    const QVector<QPointF> local{{-w, -h}, {0, -h}, {w, -h}, {w, 0}, {w, h}, {0, h}, {-w, h}, {-w, 0},
                                 {0, -h - std::max(6.0, px(28))}};
    QVector<QPointF> out;
    for (const auto& p : local) out << e.rectMm.center() + rotated(p, e.rotationDeg);
    return out;
}

QPointF CanvasView::rotationHandleMm(const QString& id) const {
    const Element* e = element(id);
    return e ? handlePositions(*e).last() : QPointF();
}

QRectF CanvasView::selectionBounds() const {
    QRectF u;
    for (const QString& id : m_selection)
        if (const Element* e = element(id)) {
            // rotated parts contribute their rotated bounding box
            QTransform t;
            t.translate(e->rectMm.center().x(), e->rectMm.center().y());
            t.rotate(e->rotationDeg);
            const QRectF r = t.mapRect(QRectF(-e->rectMm.width() / 2, -e->rectMm.height() / 2, e->rectMm.width(), e->rectMm.height()));
            u = u.isNull() ? r : u.united(r);
        }
    return u;
}

void CanvasView::setGridFlags(int flags) {
    m_grid = flags;
    viewport()->update();
}

void CanvasView::setCustomGrid(int cols, int rows) {
    m_gridCols = std::max(1, cols);
    m_gridRows = std::max(1, rows);
    viewport()->update();
}

QVector<QRectF> CanvasView::gridSnapLines() const {
    QVector<QRectF> out;
    if (!m_model) return out;
    const QRectF pr = pageRect();
    if (m_grid & GridThirds)
        for (double k : {1.0 / 3, 2.0 / 3}) {
            out << QRectF(pr.left() + pr.width() * k, pr.top(), 0, pr.height());
            out << QRectF(pr.left(), pr.top() + pr.height() * k, pr.width(), 0);
        }
    if (m_grid & GridCustom) {
        for (int i = 1; i < m_gridCols; ++i) out << QRectF(pr.left() + pr.width() * i / m_gridCols, pr.top(), 0, pr.height());
        for (int i = 1; i < m_gridRows; ++i) out << QRectF(pr.left(), pr.top() + pr.height() * i / m_gridRows, pr.width(), 0);
    }
    return out;
}

QString CanvasView::dragInfo() const {
    if (!m_model || m_selection.isEmpty()) return {};
    const QRectF r = selectionBounds();
    auto mm = [](double v) { return QString::number(v, 'f', 1); };
    switch (m_mode) {
        case Mode::Move: return QStringLiteral("X %1 · Y %2 mm").arg(mm(r.left()), mm(r.top()));
        case Mode::Resize:
        case Mode::GroupScale: return QStringLiteral("%1 × %2 mm").arg(mm(r.width()), mm(r.height()));
        case Mode::Rotate:
            if (const Element* e = element(m_selection.first())) return QStringLiteral("%1°").arg(qRound(e->rotationDeg));
            return {};
        default: return {};
    }
}

void CanvasView::setCompare(bool on) {
    if (m_compare == on) return;
    m_compare = on;
    applyCompareVisibility();
    viewport()->update();
}

void CanvasView::applyCompareVisibility() {
    if (!m_model || m_page >= m_model->doc().pages.size()) return;
    for (const auto& e : m_model->doc().pages[m_page].elements)
        if (QGraphicsItem* it = m_items.value(e.id)) it->setVisible(!e.hidden && (!m_compare || e.kind == ElementKind::Image));
}

bool CanvasView::enableGpu() {
    const QString plat = QGuiApplication::platformName();
    if (plat == "offscreen" || plat == "minimal") return false;
    auto* gl = new QOpenGLWidget;
    QSurfaceFormat f;
    f.setSamples(4);
    gl->setFormat(f);
    setViewport(gl);
    viewport()->setAcceptDrops(true);
    setViewportUpdateMode(QGraphicsView::FullViewportUpdate);
    return true;
}

QMenu* CanvasView::buildContextMenu() {
    auto* m = new QMenu;
    auto add = [&](QMenu* menu, const QString& name, const QString& icon, const QString& text, auto fn, bool enabled = true) {
        QAction* a = menu->addAction(nicon(icon), text);
        a->setObjectName(name);
        a->setEnabled(enabled);
        QObject::connect(a, &QAction::triggered, this, fn);
        return a;
    };
    const QStringList sel = m_selection;
    const bool any = !sel.isEmpty(), multi = sel.size() > 1;
    add(m, "duplicate", "copy", QStringLiteral("Nhân bản	Ctrl+D"), [this, sel] { selectIds(duplicateElements(*m_model, m_page, sel, QPointF(5, 5))); }, any);
    add(m, "delete", "trash", QStringLiteral("Xóa	Delete"), [this, sel] { removeElements(*m_model, m_page, sel); selectIds({}); }, any);
    m->addSeparator();
    add(m, "group", "group", QStringLiteral("Nhóm lại	Ctrl+G"), [this, sel] { group(*m_model, m_page, sel); }, multi);
    add(m, "ungroup", "ungroup", QStringLiteral("Tách nhóm	Ctrl+Shift+G"), [this, sel] { ungroup(*m_model, m_page, sel); }, any);
    QMenu* align = m->addMenu(nicon("align-horizontal-justify-center"), QStringLiteral("Căn đều"));
    const struct { const char* name; const char* icon; QString text; AlignHow how; } aligns[] = {
        {"alignLeft", "align-horizontal-justify-start", QStringLiteral("Mép trái"), AlignHow::Left},
        {"alignHCenter", "align-horizontal-justify-center", QStringLiteral("Giữa ngang"), AlignHow::HCenter},
        {"alignRight", "align-horizontal-justify-end", QStringLiteral("Mép phải"), AlignHow::Right},
        {"alignTop", "align-vertical-justify-start", QStringLiteral("Mép trên"), AlignHow::Top},
        {"alignVCenter", "align-vertical-justify-center", QStringLiteral("Giữa dọc"), AlignHow::VCenter},
        {"alignBottom", "align-vertical-justify-end", QStringLiteral("Mép dưới"), AlignHow::Bottom}};
    for (const auto& a : aligns) add(align, a.name, a.icon, a.text, [this, sel, how = a.how] { alignElements(*m_model, m_page, sel, how); }, multi);
    align->addSeparator();
    add(align, "distributeH", "align-horizontal-space-around", QStringLiteral("Phân bố đều ngang"), [this, sel] { distributeElements(*m_model, m_page, sel, Qt::Horizontal); }, sel.size() > 2);
    add(align, "distributeV", "align-vertical-space-around", QStringLiteral("Phân bố đều dọc"), [this, sel] { distributeElements(*m_model, m_page, sel, Qt::Vertical); }, sel.size() > 2);
    QMenu* order = m->addMenu(nicon("layers"), QStringLiteral("Thứ tự lớp"));
    add(order, "bringToFront", "bring-to-front", QStringLiteral("Lên trên cùng	Ctrl+Shift+]"), [this, sel] { for (const auto& id : sel) reorder(*m_model, m_page, id, 100000); }, any);
    add(order, "bringForward", "chevron-right", QStringLiteral("Lên một lớp	Ctrl+]"), [this, sel] { for (const auto& id : sel) reorder(*m_model, m_page, id, 1); }, any);
    add(order, "sendBackward", "chevron-down", QStringLiteral("Xuống một lớp	Ctrl+["), [this, sel] { for (const auto& id : sel) reorder(*m_model, m_page, id, -1); }, any);
    add(order, "sendToBack", "send-to-back", QStringLiteral("Xuống dưới cùng	Ctrl+Shift+["), [this, sel] { for (const auto& id : sel) reorder(*m_model, m_page, id, -100000); }, any);
    m->addSeparator();
    bool locked = false;
    for (const QString& id : sel) if (const Element* e = element(id)) locked |= e->locked;
    add(m, "lock", locked ? "lock-open" : "lock", locked ? QStringLiteral("Mở khóa") : QStringLiteral("Khóa"), [this, sel, locked] { setLocked(*m_model, m_page, sel, !locked); }, any);
    add(m, "hide", "eye-off", QStringLiteral("Ẩn"), [this, sel] { ni::setHidden(*m_model, m_page, sel, true); selectIds({}); }, any);
    return m;
}

void CanvasView::contextMenuEvent(QContextMenuEvent* ev) {
    if (!m_model) return;
    const QString id = elementAt(mapToScene(ev->pos()));
    if (!id.isEmpty() && !m_selection.contains(id)) selectIds(selectionUnit(m_model->doc().pages[m_page], id));
    std::unique_ptr<QMenu> m(buildContextMenu());
    m->exec(ev->globalPos());
}

void CanvasView::setPreview(const QImage& img) {
    m_preview = img;
    viewport()->update();
}

void CanvasView::clearPreview() {
    if (m_preview.isNull()) return;
    m_preview = QImage();
    viewport()->update();
}

QRect CanvasView::selectionViewportRect() const {
    const QRectF b = selectionBounds();
    return b.isNull() ? QRect() : mapFromScene(b).boundingRect();
}

int CanvasView::handleAt(QPointF s) const {
    if (cropMode() || m_selection.isEmpty()) return -1;
    if (m_selection.size() > 1) {
        Element box;
        box.rectMm = selectionBounds();
        const auto hs = handlePositions(box);
        const double r = px(8);
        for (int i : {0, 2, 4, 6})  // the group box scales from its corners only
            if (QLineF(hs[i], s).length() <= r) return i;
        return -1;
    }
    const Element* e = element(m_selection.first());
    if (!e || e->locked) return -1;
    const auto hs = handlePositions(*e);
    const double r = px(8);
    for (int i = hs.size() - 1; i >= 0; --i)
        if (QLineF(hs[i], s).length() <= r) return i;
    return -1;
}

QPointF CanvasView::focusFor(const QString& path) const {
    return focusPoint(sharedFaceDetector().detect(m_prov->proxy(path, 1024)));
}

void CanvasView::enterCropMode(const QString& id) {
    auto* f = dynamic_cast<FrameItem*>(m_items.value(id));
    const Element* e = element(id);
    if (!f || !e || !f->hasImage() || e->locked) return;
    m_cropId = id;
    m_cropOrig = std::get<ImageElement>(e->data).crop;
    f->setShowFullImage(true);
    selectIds({id});
}

void CanvasView::exitCropMode() {
    if (auto* f = dynamic_cast<FrameItem*>(m_items.value(m_cropId))) f->setShowFullImage(false);
    m_cropId.clear();
    ++m_gesture;
    viewport()->update();
}

void CanvasView::mousePressEvent(QMouseEvent* ev) {
    setFocus();
    if (!m_model || ev->button() != Qt::LeftButton) return;
    const QPointF s = mapToScene(ev->position().toPoint());
    m_pressMm = s;
    m_lastMove = s;
    m_pressMods = ev->modifiers();
    ++m_gesture;
    m_guides.clear();
    if (cropMode()) {
        if (elementAt(s) == m_cropId || element(m_cropId)) {
            const Element* e = element(m_cropId);
            const QPointF local = rotated(s - e->rectMm.center(), -e->rotationDeg);
            // Inside the frame or on the faint full image: pan. Clicking far outside exits crop mode.
            auto* f = dynamic_cast<FrameItem*>(m_items.value(m_cropId));
            const QTransform t = imageToFrame(std::get<ImageElement>(e->data).crop, f->proxy().size(), e->rectMm.size());
            const QPointF img = t.inverted().map(local + QPointF(e->rectMm.width() / 2, e->rectMm.height() / 2));
            if (QRectF(QPointF(0, 0), QSizeF(f->proxy().size())).contains(img)) {
                m_mode = Mode::CropPan;
                m_orig = *e;
                return;
            }
        }
        exitCropMode();
    }
    const int h = handleAt(s);
    if (h >= 0 && m_selection.size() > 1) {
        m_groupOrig.clear();
        for (const QString& sid : m_selection)
            if (const Element* e = element(sid)) m_groupOrig << *e;
        m_groupBounds = selectionBounds();
        m_handle = h;
        const QRectF b = m_groupBounds;
        m_groupAnchor = h == 0 ? b.bottomRight() : h == 2 ? b.bottomLeft() : h == 4 ? b.topLeft() : b.topRight();
        m_mode = Mode::GroupScale;
        return;
    }
    if (h >= 0) {
        m_orig = *element(m_selection.first());
        m_handle = h;
        m_mode = h == 8 ? Mode::Rotate : Mode::Resize;
        return;
    }
    const QString id = elementAt(s);
    if (id.isEmpty()) {
        m_mode = Mode::None;
        selectIds({});
        return;
    }
    if (ev->modifiers() & Qt::ControlModifier) {
        const Element* e = element(id);
        if (e && e->kind == ElementKind::Image && !std::get<ImageElement>(e->data).path.isEmpty()) {
            m_mode = Mode::Swap;
            m_swapFrom = id;
            setCursor(Qt::DragCopyCursor);
            return;
        }
    }
    // A plain click selects the whole group; double-click then picks a single part (see mouseDoubleClickEvent).
    const QStringList unit = selectionUnit(m_model->doc().pages[m_page], id);
    if (ev->modifiers() & Qt::ShiftModifier) {
        QStringList sel = m_selection;
        if (sel.contains(id)) {
            for (const QString& u : unit) sel.removeAll(u);
        } else {
            for (const QString& u : unit) if (!sel.contains(u)) sel << u;
        }
        selectIds(sel);
    } else if (!m_selection.contains(id)) {
        selectIds(unit);
    }
    m_mode = Mode::Move;
    m_origRects.clear();
    for (const QString& sid : m_selection)
        if (const Element* e = element(sid)) m_origRects.insert(sid, e->rectMm);
}

void CanvasView::mouseMoveEvent(QMouseEvent* ev) {
    if (!m_model || m_mode == Mode::None) {
        QGraphicsView::mouseMoveEvent(ev);
        return;
    }
    const QPointF s = mapToScene(ev->position().toPoint());
    const Qt::KeyboardModifiers mods = ev->modifiers() | m_pressMods;
    const bool noSnap = mods & Qt::AltModifier;
    const Document& d = m_model->doc();
    const double thr = px(6);
    QVector<QRectF> fold;
    if (d.settings.spread) fold << QRectF(d.settings.pageSizeMm.width(), 0, 0, d.settings.pageSizeMm.height());
    switch (m_mode) {
        case Mode::Move: {
            QPointF delta = s - m_pressMm;
            QRectF uni;
            for (auto it = m_origRects.begin(); it != m_origRects.end(); ++it) uni = uni.isNull() ? *it : uni.united(*it);
            m_guides.clear();
            if (!noSnap && !uni.isNull()) {
                QVector<QRectF> others = fold + gridSnapLines();
                for (const auto& e : d.pages[m_page].elements)
                    if (!m_origRects.contains(e.id) && !e.hidden) others << e.rectMm;
                SnapResult r = snapMove(uni.translated(delta), others, pageRect(), d.settings.safeMarginMm, thr);
                delta += r.rect.topLeft() - uni.translated(delta).topLeft();
                m_guides = r.guides;
            }
            const auto orig = m_origRects;
            m_model->editPage(m_page, [&](Page& p) {
                for (auto& e : p.elements)
                    if (orig.contains(e.id) && !e.locked) e.rectMm = orig.value(e.id).translated(delta);
            }, QStringLiteral("Di chuyển"), m_gesture);
            break;
        }
        case Mode::Resize: {
            const QRectF L(-m_orig.rectMm.width() / 2, -m_orig.rectMm.height() / 2, m_orig.rectMm.width(), m_orig.rectMm.height());
            const QPointF p = rotated(s - m_orig.rectMm.center(), -m_orig.rotationDeg);
            const Qt::Edges ed = edgesFor(m_handle);
            QRectF n = L;
            if (ed & Qt::LeftEdge) n.setLeft(std::min(p.x(), L.right() - kMinSizeMm));
            if (ed & Qt::RightEdge) n.setRight(std::max(p.x(), L.left() + kMinSizeMm));
            if (ed & Qt::TopEdge) n.setTop(std::min(p.y(), L.bottom() - kMinSizeMm));
            if (ed & Qt::BottomEdge) n.setBottom(std::max(p.y(), L.top() + kMinSizeMm));
            const bool isText = m_orig.kind == ElementKind::Text;
            const bool uniform = isCorner(m_handle) && (isText || (mods & Qt::ShiftModifier));
            double scale = 1.0;
            if (uniform) {
                scale = std::max(n.width() / L.width(), n.height() / L.height());
                const QSizeF sz = L.size() * scale;
                const QPointF anchor((ed & Qt::LeftEdge) ? L.right() : L.left(), (ed & Qt::TopEdge) ? L.bottom() : L.top());
                n = QRectF(QPointF((ed & Qt::LeftEdge) ? anchor.x() - sz.width() : anchor.x(),
                                   (ed & Qt::TopEdge) ? anchor.y() - sz.height() : anchor.y()), sz);
            }
            const QPointF center = m_orig.rectMm.center() + rotated(n.center(), m_orig.rotationDeg);
            QRectF rect(center - QPointF(n.width() / 2, n.height() / 2), n.size());
            m_guides.clear();
            if (!uniform && !noSnap && qFuzzyIsNull(m_orig.rotationDeg)) {
                QVector<QRectF> others = fold;
                for (const auto& e : d.pages[m_page].elements)
                    if (e.id != m_orig.id && !e.hidden) others << e.rectMm;
                SnapResult r = snapResize(rect, ed, others, pageRect(), d.settings.safeMarginMm, thr);
                rect = r.rect;
                m_guides = r.guides;
            }
            const Element orig = m_orig;
            m_model->editPage(m_page, [&](Page& pg) {
                for (auto& e : pg.elements) {
                    if (e.id != orig.id) continue;
                    e.rectMm = rect;
                    if (uniform && isText) {
                        auto& t = std::get<TextElement>(e.data);
                        t.style.sizePt = std::get<TextElement>(orig.data).style.sizePt * scale;
                    }
                    if (auto* im = std::get_if<ImageElement>(&e.data)) {
                        if (const auto* inf = &im->path; !inf->isEmpty()) {
                            const ImageInfo info = m_prov->info(im->path);
                            if (info.exists) im->crop = clampCrop(std::get<ImageElement>(orig.data).crop, info.sizePx, rect.size());
                        }
                    }
                }
            }, QStringLiteral("Đổi kích thước"), m_gesture);
            break;
        }
        case Mode::Rotate: {
            const QPointF v = s - m_orig.rectMm.center();
            double a = qRadiansToDegrees(std::atan2(v.x(), -v.y()));
            if (mods & Qt::ShiftModifier) a = std::round(a / 15.0) * 15.0;
            if (a < 0) a += 360;
            if (a >= 359.5) a = 0;
            setElementRect(*m_model, m_page, m_orig.id, m_orig.rectMm, a, m_gesture);
            break;
        }
        case Mode::CropPan: {
            const Element* e = element(m_cropId);
            auto* f = dynamic_cast<FrameItem*>(m_items.value(m_cropId));
            if (!e || !f) break;
            const auto& ie = std::get<ImageElement>(e->data);
            const QSize img = f->proxy().size();
            const QTransform t = imageToFrame(ie.crop, img, e->rectMm.size());
            const QPointF dl = rotated(s - m_lastMove, -e->rotationDeg);
            // Map the frame-space delta into image pixels (linear part only), then move the center the other way.
            const QTransform lin(t.m11(), t.m12(), t.m21(), t.m22(), 0, 0);
            const QPointF di = lin.inverted().map(dl);
            CropState c = ie.crop;
            c.center -= QPointF((ie.crop.flipH ? -di.x() : di.x()) / img.width(), (ie.crop.flipV ? -di.y() : di.y()) / img.height());
            c.userAdjusted = true;
            setCrop(*m_model, m_page, m_cropId, clampCrop(c, img, e->rectMm.size()), m_gesture);
            break;
        }
        case Mode::GroupScale: {
            const QRectF b = m_groupBounds;
            const QPointF a = m_groupAnchor;
            const double kx = std::abs(s.x() - a.x()) / std::max(1e-6, b.width());
            const double ky = std::abs(s.y() - a.y()) / std::max(1e-6, b.height());
            const double k = std::max(kMinSizeMm / std::max(1e-6, std::min(b.width(), b.height())), std::max(kx, ky));
            scaleElements(*m_model, m_page, m_groupOrig, a, k, m_gesture);
            m_guides.clear();
            break;
        }
        case Mode::Swap:
        case Mode::None:
            break;
    }
    m_lastMove = s;
}

void CanvasView::mouseReleaseEvent(QMouseEvent* ev) {
    if (m_mode == Mode::Swap && m_model) {
        const QString to = elementAt(mapToScene(ev->position().toPoint()));
        const Element* a = element(m_swapFrom);
        const Element* b = element(to);
        if (a && b && to != m_swapFrom && b->kind == ElementKind::Image && !b->locked && !a->locked) {
            const QString pa = std::get<ImageElement>(a->data).path, pb = std::get<ImageElement>(b->data).path;
            const QString ida = a->id, idb = b->id;
            const QSizeF sa = a->rectMm.size(), sb = b->rectMm.size();
            auto fill = [&](const QString& path, QSizeF frame) {
                CropState c;
                if (path.isEmpty()) return c;
                const ImageInfo inf = m_prov->info(path);
                return inf.exists ? autoFill(inf.sizePx, frame, focusFor(path)) : c;
            };
            const CropState ca = fill(pb, sa), cb = fill(pa, sb);
            m_model->editPage(m_page, [&](Page& p) {
                for (auto& e : p.elements) {
                    if (e.id == ida) { auto& im = std::get<ImageElement>(e.data); im.path = pb; im.crop = ca; }
                    if (e.id == idb) { auto& im = std::get<ImageElement>(e.data); im.path = pa; im.crop = cb; }
                }
            }, QStringLiteral("Đổi chỗ ảnh"));
        }
        unsetCursor();
    }
    m_mode = Mode::None;
    m_handle = -1;
    m_guides.clear();
    viewport()->update();
    QGraphicsView::mouseReleaseEvent(ev);
}

void CanvasView::mouseDoubleClickEvent(QMouseEvent* ev) {
    const QString id = elementAt(mapToScene(ev->position().toPoint()));
    const Element* e = element(id);
    if (e && m_selection.size() > 1 && m_selection.contains(id) && !e->groupId.isEmpty()) {
        selectIds({id});  // step into the group: this part alone can now be moved, styled or edited
        return;
    }
    if (e && e->kind == ElementKind::Image) enterCropMode(id);
    if (e && e->kind == ElementKind::Text && !e->locked) editTextInline(id);
}

void CanvasView::editTextInline(const QString& id) {
    const Element* e = element(id);
    if (!e || e->kind != ElementKind::Text) return;
    if (!m_inline) {
        m_inline = new QPlainTextEdit(viewport());
        m_inline->setObjectName("inlineTextEditor");
        m_inline->setToolTip(QStringLiteral("Ctrl+Enter để xong, Esc để hủy"));
        m_inline->installEventFilter(this);
    }
    selectIds({id});
    m_inlineId = id;
    QPolygonF poly;
    for (const QPointF& c : {QPointF(-0.5, -0.5), QPointF(0.5, -0.5), QPointF(0.5, 0.5), QPointF(-0.5, 0.5)})
        poly << e->rectMm.center() + rotated(QPointF(c.x() * e->rectMm.width(), c.y() * e->rectMm.height()), e->rotationDeg);
    QRect r = mapFromScene(poly).boundingRect();
    r.setWidth(std::max(r.width(), 260));
    r.setHeight(std::max(r.height(), 70));
    QFont f = m_inline->font();
    f.setPixelSize(16);
    m_inline->setFont(f);
    m_inline->setGeometry(r.intersected(viewport()->rect().adjusted(0, 0, -2, -2)).isEmpty() ? QRect(20, 20, 300, 80) : r);
    m_inline->setPlainText(std::get<TextElement>(e->data).text);
    m_inline->selectAll();
    m_inline->show();
    m_inline->setFocus();
}

void CanvasView::commitInlineEdit(bool apply) {
    if (!m_inline || m_inlineId.isEmpty()) return;
    const QString id = m_inlineId;
    m_inlineId.clear();
    m_inline->hide();
    const Element* e = element(id);
    if (apply && e) {
        const QString v = normalizeInput(m_inline->toPlainText());
        if (v != std::get<TextElement>(e->data).text) setText(*m_model, m_page, id, v);
    }
    setFocus();
}

bool CanvasView::eventFilter(QObject* obj, QEvent* ev) {
    if (obj == m_inline) {
        if (ev->type() == QEvent::KeyPress) {
            auto* k = static_cast<QKeyEvent*>(ev);
            if ((k->key() == Qt::Key_Return || k->key() == Qt::Key_Enter) && (k->modifiers() & Qt::ControlModifier)) {
                commitInlineEdit(true);
                return true;
            }
            if (k->key() == Qt::Key_Escape) {
                commitInlineEdit(false);
                return true;
            }
        } else if (ev->type() == QEvent::FocusOut) {
            commitInlineEdit(true);
        }
    }
    return QGraphicsView::eventFilter(obj, ev);
}

void CanvasView::wheelEvent(QWheelEvent* ev) {
    if (cropMode()) {
        const Element* e = element(m_cropId);
        auto* f = dynamic_cast<FrameItem*>(m_items.value(m_cropId));
        if (e && f) {
            CropState c = std::get<ImageElement>(e->data).crop;
            c.scale = std::clamp(c.scale * std::pow(1.1, ev->angleDelta().y() / 120.0), 1.0, 4.0);
            c.userAdjusted = true;
            setCrop(*m_model, m_page, m_cropId, clampCrop(c, f->proxy().size(), e->rectMm.size()), m_gesture);
        }
        return;
    }
    if (ev->modifiers() & Qt::ControlModifier) {
        const double f = std::pow(1.15, ev->angleDelta().y() / 120.0);
        const double z = std::clamp(zoom() * f, 0.05, 40.0);
        scale(z / zoom(), z / zoom());
        emit zoomChanged(zoom());
        return;
    }
    QGraphicsView::wheelEvent(ev);
}

void CanvasView::keyReleaseEvent(QKeyEvent* ev) {
    if (ev->key() == Qt::Key_Backslash && !ev->isAutoRepeat()) {
        setCompare(false);
        return;
    }
    QGraphicsView::keyReleaseEvent(ev);
}

void CanvasView::keyPressEvent(QKeyEvent* ev) {
    if (!m_model) return;
    if (ev->key() == Qt::Key_Backslash) {
        if (!ev->isAutoRepeat()) setCompare(true);
        return;
    }
    const bool ctrl = ev->modifiers() & Qt::ControlModifier;
    const bool shift = ev->modifiers() & Qt::ShiftModifier;
    if (cropMode() && (ev->key() == Qt::Key_Return || ev->key() == Qt::Key_Enter || ev->key() == Qt::Key_Escape)) {
        exitCropMode();
        return;
    }
    if (ctrl && ev->key() == Qt::Key_Z) { shift ? m_model->undoStack()->redo() : m_model->undoStack()->undo(); return; }
    if (ctrl && ev->key() == Qt::Key_Y) { m_model->undoStack()->redo(); return; }
    if (m_selection.isEmpty()) { QGraphicsView::keyPressEvent(ev); return; }
    const double step = shift ? 5.0 : 0.5;
    QPointF d;
    switch (ev->key()) {
        case Qt::Key_Left: d = {-step, 0}; break;
        case Qt::Key_Right: d = {step, 0}; break;
        case Qt::Key_Up: d = {0, -step}; break;
        case Qt::Key_Down: d = {0, step}; break;
        case Qt::Key_Delete:
        case Qt::Key_Backspace: removeElements(*m_model, m_page, expandGroups(m_model->doc().pages[m_page], m_selection)); return;
        case Qt::Key_Escape: selectIds({}); return;
        case Qt::Key_D: if (ctrl) { selectIds(duplicateElements(*m_model, m_page, m_selection, QPointF(5, 5))); return; } break;
        case Qt::Key_G:
            if (ctrl && shift) { ungroup(*m_model, m_page, m_selection); return; }
            if (ctrl && m_selection.size() > 1) { group(*m_model, m_page, m_selection); return; }
            break;
        case Qt::Key_BracketRight: if (ctrl) { for (const auto& id : m_selection) reorder(*m_model, m_page, id, shift ? 100000 : 1); return; } break;
        case Qt::Key_BracketLeft: if (ctrl) { for (const auto& id : m_selection) reorder(*m_model, m_page, id, shift ? -100000 : -1); return; } break;
        default: break;
    }
    if (!d.isNull()) {
        moveElements(*m_model, m_page, m_selection, d, -1);
        return;
    }
    QGraphicsView::keyPressEvent(ev);
}

QStringList CanvasView::imagePathsFromMime(const QMimeData* mime) const {
    QStringList out;
    if (!mime || !mime->hasUrls()) return out;
    static const QStringList exts{"jpg", "jpeg", "png", "tif", "tiff", "webp", "bmp"};
    for (const QUrl& u : mime->urls())
        if (u.isLocalFile() && exts.contains(QFileInfo(u.toLocalFile()).suffix().toLower())) out << u.toLocalFile();
    return out;
}

static const char* kTemplateMime = "application/x-ni-template";

void CanvasView::dragEnterEvent(QDragEnterEvent* ev) {
    if (ev->mimeData()->hasFormat(kTemplateMime) || !imagePathsFromMime(ev->mimeData()).isEmpty()) ev->acceptProposedAction();
}

void CanvasView::dragMoveEvent(QDragMoveEvent* ev) {
    if (ev->mimeData()->hasFormat(kTemplateMime) || !imagePathsFromMime(ev->mimeData()).isEmpty()) ev->acceptProposedAction();
}

void CanvasView::dropEvent(QDropEvent* ev) {
    if (ev->mimeData()->hasFormat(kTemplateMime)) {
        ev->acceptProposedAction();
        emit templateDropped(QString::fromUtf8(ev->mimeData()->data(kTemplateMime)), mapToScene(ev->position().toPoint()));
        return;
    }
    const QStringList paths = imagePathsFromMime(ev->mimeData());
    if (paths.isEmpty() || !m_model) return;
    ev->acceptProposedAction();
    const QPointF s = mapToScene(ev->position().toPoint());
    const QString id = elementAt(s);
    const Element* e = element(id);
    if (e && e->kind == ElementKind::Image && !e->locked) {
        const ImageInfo inf = m_prov->info(paths.first());
        if (!inf.exists) return;
        setImagePath(*m_model, m_page, id, paths.first(), autoFill(inf.sizePx, e->rectMm.size(), focusFor(paths.first())));
        return;
    }
    QVector<Element> add;
    QPointF at = s;
    for (const QString& p : paths) {
        const ImageInfo inf = m_prov->info(p);
        if (!inf.exists) continue;
        const double w = pageRect().width() / 3;
        const double h = w * inf.sizePx.height() / std::max(1, inf.sizePx.width());
        Element ne;
        ne.id = newId();
        ne.kind = ElementKind::Image;
        ne.rectMm = QRectF(at - QPointF(w / 2, h / 2), QSizeF(w, h));
        ImageElement ie;
        ie.path = p;
        ie.crop = autoFill(inf.sizePx, ne.rectMm.size(), QPointF(0.5, 0.5));
        ne.data = ie;
        add << ne;
        at += QPointF(8, 8);
    }
    if (!add.isEmpty()) selectIds(addElements(*m_model, m_page, add, QStringLiteral("Thêm ảnh")));
}

void CanvasView::drawBackground(QPainter* p, const QRectF& rect) {
    QGraphicsView::drawBackground(p, rect);
    if (!m_model || m_page >= m_model->doc().pages.size()) return;
    const Document& d = m_model->doc();
    const double b = d.settings.bleedMm;
    const QRectF full = pageRect().adjusted(-b, -b, b, b);
    const QString key = bgKey(d.pages[m_page], d.canvasSizeMm(), b);
    if (key != m_bgKey) {
        Document bg;
        bg.settings = d.settings;
        Page pg = d.pages[m_page];
        pg.elements.clear();
        bg.pages = {pg};
        RenderOptions o;
        o.preview = true;
        o.drawLogo = false;
        o.dpi = std::clamp(int(1600 / (std::max(full.width(), full.height()) / 25.4)), 20, 150);
        m_bgCache = renderPage(bg, 0, *m_prov, o);
        m_bgKey = key;
    }
    p->save();
    p->setRenderHint(QPainter::SmoothPixmapTransform);
    p->drawImage(full, m_bgCache);
    p->restore();
}

void CanvasView::drawForeground(QPainter* p, const QRectF&) {
    if (!m_model || m_page >= m_model->doc().pages.size()) return;
    const Document& d = m_model->doc();
    const QRectF pr = pageRect();
    const double b = d.settings.bleedMm;
    p->save();
    p->setRenderHint(QPainter::Antialiasing);
    if (m_showBleed && b > 0) {
        QPainterPath outer;
        outer.addRect(pr.adjusted(-b, -b, b, b));
        QPainterPath inner;
        inner.addRect(pr);
        p->fillPath(outer.subtracted(inner), QColor(220, 60, 60, 40));
    }
    if (d.logo.enabled && QFileInfo::exists(d.logo.path)) {
        QImage logo;
        if (d.logo.path.endsWith(".svg", Qt::CaseInsensitive)) {
            QSvgRenderer r(d.logo.path);
            const QSizeF ds = r.defaultSize();
            logo = QImage(QSize(600, std::max(1, int(600 * ds.height() / std::max(1.0, ds.width())))), QImage::Format_ARGB32_Premultiplied);
            logo.fill(Qt::transparent);
            QPainter lp(&logo);
            r.render(&lp);
        } else {
            logo = m_prov->proxy(d.logo.path, 1024);
        }
        if (!logo.isNull()) {
            const double h = d.logo.widthMm * logo.height() / std::max(1, logo.width());
            const QPointF c(d.logo.posNorm.x() * pr.width(), d.logo.posNorm.y() * pr.height());
            p->save();
            p->setOpacity(d.logo.opacity);
            p->setRenderHint(QPainter::SmoothPixmapTransform);
            p->drawImage(QRectF(c - QPointF(d.logo.widthMm / 2, h / 2), QSizeF(d.logo.widthMm, h)), logo);
            p->restore();
        }
    }
    p->setPen(QPen(QColor(0, 0, 0, 90), 0));
    p->setBrush(Qt::NoBrush);
    p->drawRect(pr);
    if (m_showSafe && d.settings.safeMarginMm > 0 && d.settings.kind != DocKind::Social) {
        const double m = d.settings.safeMarginMm;
        p->setPen(QPen(QColor(40, 120, 220, 120), 0, Qt::DashLine));
        if (d.settings.spread) {
            const double w = d.settings.pageSizeMm.width();
            p->drawRect(QRectF(m, m, w - 2 * m, pr.height() - 2 * m));
            p->drawRect(QRectF(w + m, m, w - 2 * m, pr.height() - 2 * m));
        } else {
            p->drawRect(pr.adjusted(m, m, -m, -m));
        }
    }
    if (d.settings.spread) {
        p->setPen(QPen(QColor(0, 0, 0, 110), 0, Qt::DashDotLine));
        const double x = d.settings.pageSizeMm.width();
        p->drawLine(QPointF(x, -b), QPointF(x, pr.height() + b));
    }
    if (m_grid) {
        p->save();
        p->setClipRect(pr);
        const QColor line(255, 255, 255, 150), shade(0, 0, 0, 60);
        auto pen = [&](Qt::PenStyle st) { QPen q(line, px(1), st); return q; };
        if (m_grid & GridCustom) {
            p->setPen(pen(Qt::SolidLine));
            p->setOpacity(0.55);
            for (int i = 1; i < m_gridCols; ++i) p->drawLine(QPointF(pr.width() * i / m_gridCols, 0), QPointF(pr.width() * i / m_gridCols, pr.height()));
            for (int i = 1; i < m_gridRows; ++i) p->drawLine(QPointF(0, pr.height() * i / m_gridRows), QPointF(pr.width(), pr.height() * i / m_gridRows));
            p->setOpacity(1);
        }
        if (m_grid & GridThirds) {
            p->setPen(pen(Qt::SolidLine));
            for (double k : {1.0 / 3, 2.0 / 3}) {
                p->drawLine(QPointF(pr.width() * k, 0), QPointF(pr.width() * k, pr.height()));
                p->drawLine(QPointF(0, pr.height() * k), QPointF(pr.width(), pr.height() * k));
            }
        }
        if (m_grid & GridCenter) {
            p->setPen(QPen(QColor(227, 163, 95, 220), px(1), Qt::DashLine));
            p->drawLine(QPointF(pr.center().x(), 0), QPointF(pr.center().x(), pr.height()));
            p->drawLine(QPointF(0, pr.center().y()), QPointF(pr.width(), pr.center().y()));
        }
        if (m_grid & GridSocialSafe) {
            const double aspect = pr.height() / std::max(1.0, pr.width());
            if (aspect > 1.6) {  // story / reel: UI covers the top ~13% and bottom ~18%
                p->fillRect(QRectF(0, 0, pr.width(), pr.height() * 0.13), shade);
                p->fillRect(QRectF(0, pr.height() * 0.82, pr.width(), pr.height() * 0.18), shade);
                p->setPen(pen(Qt::DashLine));
                p->drawLine(QPointF(0, pr.height() * 0.13), QPointF(pr.width(), pr.height() * 0.13));
                p->drawLine(QPointF(0, pr.height() * 0.82), QPointF(pr.width(), pr.height() * 0.82));
            } else {  // feed: show the 1:1 grid crop and the 4:5 frame
                p->setPen(pen(Qt::DashLine));
                const double sq = std::min(pr.width(), pr.height());
                p->drawRect(QRectF(pr.center() - QPointF(sq / 2, sq / 2), QSizeF(sq, sq)));
                const double h45 = std::min(pr.height(), pr.width() * 1.25), w45 = h45 / 1.25;
                p->setPen(pen(Qt::DotLine));
                p->drawRect(QRectF(pr.center() - QPointF(w45 / 2, h45 / 2), QSizeF(w45, h45)));
            }
        }
        p->restore();
    }
    if (!m_preview.isNull()) {
        p->drawImage(pr, m_preview);
        p->restore();
        return;  // while previewing a template, the page shows only the preview
    }
    if (m_compare) {  // before/after: just the photo, no selection chrome
        p->restore();
        return;
    }
    // selection
    const QColor sel(30, 136, 229);
    for (const QString& id : expandGroups(d.pages[m_page], m_selection)) {
        const Element* e = element(id);
        if (!e) continue;
        p->save();
        p->translate(e->rectMm.center());
        p->rotate(e->rotationDeg);
        const QRectF l(-e->rectMm.width() / 2, -e->rectMm.height() / 2, e->rectMm.width(), e->rectMm.height());
        p->setPen(QPen(id == m_cropId ? QColor(255, 170, 0) : sel, px(id == m_cropId ? 2 : 1.5), m_selection.contains(id) ? Qt::SolidLine : Qt::DashLine));
        p->drawRect(l);
        p->restore();
    }
    if (m_selection.size() > 1 && !cropMode()) {
        Element box;
        box.rectMm = selectionBounds();
        const auto hs = handlePositions(box);
        p->setPen(QPen(sel, px(1.5)));
        p->setBrush(Qt::NoBrush);
        p->drawRect(box.rectMm);
        p->setBrush(Qt::white);
        const double r = px(4.5);
        for (int i : {0, 2, 4, 6}) p->drawRect(QRectF(hs[i] - QPointF(r, r), QSizeF(2 * r, 2 * r)));
    }
    if (m_selection.size() == 1 && !cropMode()) {
        if (const Element* e = element(m_selection.first()); e && !e->locked) {
            const auto hs = handlePositions(*e);
            p->setPen(QPen(sel, px(1.2)));
            p->drawLine(e->rectMm.center() + rotated(QPointF(0, -e->rectMm.height() / 2), e->rotationDeg), hs[8]);
            p->setBrush(Qt::white);
            const double r = px(4.5);
            for (int i = 0; i < 8; ++i) p->drawRect(QRectF(hs[i] - QPointF(r, r), QSizeF(2 * r, 2 * r)));
            p->setBrush(sel);
            p->drawEllipse(hs[8], r * 1.1, r * 1.1);
        }
    }
    p->setPen(QPen(QColor(230, 0, 160), px(1)));
    for (const auto& g : m_guides) {
        if (g.orientation == Qt::Vertical) p->drawLine(QPointF(g.posMm, -b - 20), QPointF(g.posMm, pr.height() + b + 20));
        else p->drawLine(QPointF(-b - 20, g.posMm), QPointF(pr.width() + b + 20, g.posMm));
    }
    if (const QString info = dragInfo(); !info.isEmpty()) {
        const QRectF sb = selectionBounds();
        QFont f = font();
        f.setPixelSize(12);
        f.setWeight(QFont::DemiBold);
        const QFontMetricsF fm(f);
        const double s = px(1);  // scene units per screen pixel
        const QSizeF box((fm.horizontalAdvance(info) + 16) * s, (fm.height() + 8) * s);
        QRectF pill(QPointF(sb.center().x() - box.width() / 2, sb.bottom() + 10 * s), box);
        p->save();
        p->setPen(Qt::NoPen);
        p->setBrush(QColor(30, 136, 229));
        p->drawRoundedRect(pill, box.height() / 2, box.height() / 2);
        p->translate(pill.topLeft());
        p->scale(s, s);
        p->setFont(f);
        p->setPen(Qt::white);
        p->drawText(QRectF(QPointF(0, 0), box / s), Qt::AlignCenter, info);
        p->restore();
    }
    p->restore();
}

}  // namespace ni
