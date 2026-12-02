#pragma once
#include <QGraphicsView>
#include <QHash>
#include <QImage>
#include <QMimeData>
#include "document_model.h"
#include "font_library.h"
#include "image_source.h"
#include "snapping.h"

namespace ni {

class ElementItem;
}
class QMenu;
class QPlainTextEdit;
namespace ni {

class CanvasView : public QGraphicsView {
    Q_OBJECT
public:
    CanvasView(DocumentModel*, ImageProvider*, const FontLibrary*, QWidget* parent = nullptr);
    enum GridFlag { GridThirds = 1, GridCenter = 2, GridCustom = 4, GridSocialSafe = 8 };
    void setGridFlags(int flags);
    int gridFlags() const { return m_grid; }
    void setCustomGrid(int columns, int rows);
    void setCompare(bool on);  // before/after: hide everything except the photos while true
    bool compare() const { return m_compare; }
    bool enableGpu();          // draw through OpenGL; false if not available on this platform
    QMenu* buildContextMenu(); // caller owns
    QString dragInfo() const;  // live "X · Y" / "W × H" readout while moving or resizing; empty otherwise
    void setModel(DocumentModel*);
    void setPage(int page);
    int page() const { return m_page; }
    QStringList selectedIds() const { return m_selection; }
    void selectIds(const QStringList&);
    void zoomToFit();
    void setZoom(double factor);
    double zoom() const { return transform().m11(); }
    QPointF mmToScene(QPointF mm) const { return mm; }
    bool cropMode() const { return !m_cropId.isEmpty(); }
    QString cropElementId() const { return m_cropId; }
    void enterCropMode(const QString& elementId);
    void editTextInline(const QString& elementId);
    void exitCropMode();
    QGraphicsItem* itemFor(const QString& elementId) const;
    QPointF rotationHandleMm(const QString& elementId) const;
    void setShowBleed(bool on) { m_showBleed = on; viewport()->update(); }
    void setShowSafeArea(bool on) { m_showSafe = on; viewport()->update(); }
    QPointF focusFor(const QString& imagePath) const;
    QRect selectionViewportRect() const;  // selected elements' bounds in viewport pixels (empty if nothing selected)
    void setPreview(const QImage& pageImage);  // drawn over the page until cleared (template hover preview)
    void clearPreview();
    bool hasPreview() const { return !m_preview.isNull(); }

signals:
    void selectionChanged(const QStringList& ids);
    void requestCropTool(const QString& elementId);
    void zoomChanged(double);
    void templateDropped(const QString& templateId, QPointF posMm);

protected:
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;
    void mouseDoubleClickEvent(QMouseEvent*) override;
    void wheelEvent(QWheelEvent*) override;
    void keyPressEvent(QKeyEvent*) override;
    void keyReleaseEvent(QKeyEvent*) override;
    void contextMenuEvent(QContextMenuEvent*) override;
    void dragEnterEvent(QDragEnterEvent*) override;
    void dragMoveEvent(QDragMoveEvent*) override;
    void dropEvent(QDropEvent*) override;
    void drawBackground(QPainter*, const QRectF&) override;
    void drawForeground(QPainter*, const QRectF&) override;
    bool eventFilter(QObject*, QEvent*) override;

private:
    enum class Mode { None, Move, Resize, Rotate, Swap, CropPan, GroupScale };
    void rebuild();
    void clearItems();
    void commitInlineEdit(bool apply);
    const Element* element(const QString& id) const;
    QString elementAt(QPointF sceneMm) const;
    int handleAt(QPointF sceneMm) const;  // 0..7 resize handles, 8 = rotate, -1 none
    QRectF selectionBounds() const;       // union of the selected rects (multi-selection box)
    QVector<QPointF> handlePositions(const Element&) const;
    double px(double pixels) const { return pixels / std::max(1e-6, zoom()); }
    QRectF pageRect() const;
    QStringList imagePathsFromMime(const QMimeData*) const;

    DocumentModel* m_model;
    ImageProvider* m_prov;
    const FontLibrary* m_fonts;
    int m_page = 0;
    QStringList m_selection;
    QHash<QString, ElementItem*> m_items;
    QHash<QString, QByteArray> m_itemKeys;
    QPlainTextEdit* m_inline = nullptr;
    QString m_inlineId;
    QVector<SnapGuide> m_guides;
    bool m_showBleed = true, m_showSafe = true;

    Mode m_mode = Mode::None;
    QPointF m_pressMm;
    int m_handle = -1;
    int m_gesture = 0;
    Element m_orig;
    QHash<QString, QRectF> m_origRects;
    QVector<Element> m_groupOrig;
    QRectF m_groupBounds;
    QPointF m_groupAnchor;
    QString m_swapFrom;
    QPointF m_lastMove;
    Qt::KeyboardModifiers m_pressMods;

    QString m_cropId;
    CropState m_cropOrig;

    QImage m_preview;
    int m_grid = 0, m_gridCols = 6, m_gridRows = 6;
    bool m_compare = false;
    void applyCompareVisibility();
    QVector<QRectF> gridSnapLines() const;
    QImage m_bgCache;
    QString m_bgKey;
};

}  // namespace ni
