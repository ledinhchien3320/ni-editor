#pragma once
#include <QHash>
#include <QObject>
#include <QUndoStack>
#include <functional>
#include "document.h"

namespace ni {

class DocumentModel : public QObject {
    Q_OBJECT
public:
    explicit DocumentModel(Document doc, QObject* parent = nullptr);
    const Document& doc() const { return m_doc; }
    QUndoStack* undoStack() { return &m_undo; }
    // Every page edit goes through here as one undoable step; edits with the same mergeKey (>= 0) on the
    // same page merge into one step (continuous drags).
    void editPage(int page, const std::function<void(Page&)>& mutate, const QString& label, int mergeKey = -1);
    void editDocument(const std::function<void(Document&)>& mutate, const QString& label);
    void setFilePath(const QString& p) { m_doc.filePath = p; }
    bool isDirty() const { return !m_undo.isClean(); }
    void markSaved() { m_undo.setClean(); }

    // used by commands
    void applyPage(int page, const Page& p);
    void applyDocument(const Document& d);

signals:
    void pageChanged(int page);
    void documentChanged();

private:
    Document m_doc;
    QUndoStack m_undo;
};

void moveElements(DocumentModel&, int page, const QStringList& ids, QPointF deltaMm, int mergeKey);
void setElementRect(DocumentModel&, int page, const QString& id, const QRectF& rectMm, double rotationDeg, int mergeKey);
void setCrop(DocumentModel&, int page, const QString& id, const CropState&, int mergeKey);
void setImagePath(DocumentModel&, int page, const QString& id, const QString& path, const CropState&);
void setImageStyle(DocumentModel&, int page, const QString& id, double cornerRadiusMm, double borderMm, const QColor& borderColor, int mergeKey);
void setText(DocumentModel&, int page, const QString& id, const QString& text);
void setTextStyle(DocumentModel&, int page, const QString& id, const TextStyle&, int mergeKey);
void setDecorationTint(DocumentModel&, int page, const QString& id, const QColor&);
void setOpacity(DocumentModel&, int page, const QString& id, double opacity, int mergeKey);
void reorder(DocumentModel&, int page, const QString& id, int delta);
void moveToIndex(DocumentModel&, int page, const QString& id, int index);  // z index, 0 = bottom (clamped)
void renameElement(DocumentModel&, int page, const QString& id, const QString& name);
QString layerLabel(const Element&);  // name, else first line of text / photo file name / "Decor"  // +1 up, -1 down, large = top/bottom
void setLocked(DocumentModel&, int page, const QStringList& ids, bool);
void setHidden(DocumentModel&, int page, const QStringList& ids, bool);
QString group(DocumentModel&, int page, const QStringList& ids);
void ungroup(DocumentModel&, int page, const QStringList& ids);
QString addElement(DocumentModel&, int page, Element e);
QStringList addElements(DocumentModel&, int page, QVector<Element> es, const QString& label);
void removeElements(DocumentModel&, int page, const QStringList& ids);
QStringList duplicateElements(DocumentModel&, int page, const QStringList& ids, QPointF offsetMm);
void setBackground(DocumentModel&, int page, const Background&);
QStringList expandGroups(const Page&, const QStringList& ids);
// What a plain click selects: the element's whole group (in z-order), or the element alone.
QStringList selectionUnit(const Page&, const QString& id);
// Uniform scale about an anchor: rect, text size, outline, shadow, image corner radius and border all follow.
Element scaledElement(const Element&, QPointF anchorMm, double scale);
// Replaces each element (matched by id) with its original scaled about the anchor; one undo step per mergeKey.
void scaleElements(DocumentModel&, int page, const QVector<Element>& originals, QPointF anchorMm, double scale, int mergeKey);
// Album photo pool: adds keep order and skip what is already there; one undo step each.
void addToPhotoPool(DocumentModel&, const QStringList& paths);
void removeFromPhotoPool(DocumentModel&, const QStringList& paths);
// How many image frames show each photo (pool photos that are not placed count 0).
QHash<QString, int> photoUsage(const Document&);

enum class AlignHow { Left, HCenter, Right, Top, VCenter, Bottom };
// Aligns to the bounds of the selection; grouped parts move together as one unit.
void alignElements(DocumentModel&, int page, const QStringList& ids, AlignHow);
// Equal gaps between units (groups or single elements); the two outermost stay where they are. Needs ≥ 3 units.
void distributeElements(DocumentModel&, int page, const QStringList& ids, Qt::Orientation);
// Sets the first selected text (page order) to `size` and scales the other selected texts by the same factor,
// so a grouped title keeps its big/small hierarchy.
void setTextSizes(DocumentModel&, int page, const QStringList& ids, double size, int mergeKey);

}  // namespace ni
