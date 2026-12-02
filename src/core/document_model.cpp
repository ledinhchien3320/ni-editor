#include "document_model.h"
#include <QFileInfo>
#include <QHash>
#include <QUndoCommand>

namespace ni {

namespace {
class EditPageCommand : public QUndoCommand {
public:
    EditPageCommand(DocumentModel* m, int page, Page before, Page after, const QString& label, int key)
        : QUndoCommand(label), m(m), page(page), before(std::move(before)), after(std::move(after)), key(key) {}
    void undo() override { m->applyPage(page, before); }
    void redo() override { m->applyPage(page, after); }
    int id() const override { return key >= 0 ? 1000 + key : -1; }
    bool mergeWith(const QUndoCommand* other) override {
        auto* o = dynamic_cast<const EditPageCommand*>(other);
        if (!o || o->page != page || o->key != key) return false;
        after = o->after;
        return true;
    }
    DocumentModel* m;
    int page;
    Page before, after;
    int key;
};

class EditDocumentCommand : public QUndoCommand {
public:
    EditDocumentCommand(DocumentModel* m, Document before, Document after, const QString& label)
        : QUndoCommand(label), m(m), before(std::move(before)), after(std::move(after)) {}
    void undo() override { m->applyDocument(before); }
    void redo() override { m->applyDocument(after); }
    DocumentModel* m;
    Document before, after;
};

template <class T>
T* dataOf(Page& p, const QString& id) {
    for (auto& e : p.elements)
        if (e.id == id) return std::get_if<T>(&e.data);
    return nullptr;
}
Element* findEl(Page& p, const QString& id) {
    for (auto& e : p.elements)
        if (e.id == id) return &e;
    return nullptr;
}
}  // namespace

DocumentModel::DocumentModel(Document doc, QObject* parent) : QObject(parent), m_doc(std::move(doc)) {}

void DocumentModel::editPage(int page, const std::function<void(Page&)>& mutate, const QString& label, int mergeKey) {
    if (page < 0 || page >= m_doc.pages.size()) return;
    Page after = m_doc.pages[page];
    mutate(after);
    m_undo.push(new EditPageCommand(this, page, m_doc.pages[page], after, label, mergeKey));
}

void DocumentModel::editDocument(const std::function<void(Document&)>& mutate, const QString& label) {
    Document after = m_doc;
    mutate(after);
    m_undo.push(new EditDocumentCommand(this, m_doc, after, label));
}

void DocumentModel::applyPage(int page, const Page& p) {
    if (page < 0 || page >= m_doc.pages.size()) return;
    m_doc.pages[page] = p;
    emit pageChanged(page);
}

void DocumentModel::applyDocument(const Document& d) {
    const QString path = m_doc.filePath;
    m_doc = d;
    m_doc.filePath = path;
    emit documentChanged();
}

QStringList expandGroups(const Page& p, const QStringList& ids) {
    QStringList groups, out = ids;
    for (const auto& e : p.elements)
        if (ids.contains(e.id) && !e.groupId.isEmpty()) groups << e.groupId;
    for (const auto& e : p.elements)
        if (!e.groupId.isEmpty() && groups.contains(e.groupId) && !out.contains(e.id)) out << e.id;
    return out;
}

void moveElements(DocumentModel& m, int page, const QStringList& ids, QPointF d, int key) {
    m.editPage(page, [&](Page& p) {
        const QStringList all = expandGroups(p, ids);
        for (auto& e : p.elements)
            if (all.contains(e.id) && !e.locked) e.rectMm.translate(d);
    }, QStringLiteral("Di chuyển"), key);
}

void setElementRect(DocumentModel& m, int page, const QString& id, const QRectF& r, double rot, int key) {
    m.editPage(page, [&](Page& p) {
        if (Element* e = findEl(p, id); e && !e->locked) { e->rectMm = r; e->rotationDeg = rot; }
    }, QStringLiteral("Đổi kích thước"), key);
}

void setCrop(DocumentModel& m, int page, const QString& id, const CropState& c, int key) {
    m.editPage(page, [&](Page& p) { if (auto* im = dataOf<ImageElement>(p, id)) im->crop = c; }, QStringLiteral("Cắt ảnh"), key);
}

void setImagePath(DocumentModel& m, int page, const QString& id, const QString& path, const CropState& c) {
    m.editPage(page, [&](Page& p) { if (auto* im = dataOf<ImageElement>(p, id)) { im->path = path; im->crop = c; } }, QStringLiteral("Đặt ảnh"));
}

void setImageStyle(DocumentModel& m, int page, const QString& id, double radius, double border, const QColor& color, int key) {
    m.editPage(page, [&](Page& p) {
        if (auto* im = dataOf<ImageElement>(p, id)) { im->cornerRadiusMm = radius; im->borderMm = border; im->borderColor = color; }
    }, QStringLiteral("Kiểu khung ảnh"), key);
}

void setText(DocumentModel& m, int page, const QString& id, const QString& text) {
    m.editPage(page, [&](Page& p) { if (auto* t = dataOf<TextElement>(p, id)) t->text = text; }, QStringLiteral("Sửa chữ"));
}

void setTextStyle(DocumentModel& m, int page, const QString& id, const TextStyle& s, int key) {
    m.editPage(page, [&](Page& p) { if (auto* t = dataOf<TextElement>(p, id)) t->style = s; }, QStringLiteral("Kiểu chữ"), key);
}

void setDecorationTint(DocumentModel& m, int page, const QString& id, const QColor& c) {
    m.editPage(page, [&](Page& p) { if (auto* d = dataOf<DecorationElement>(p, id)) d->tint = c; }, QStringLiteral("Màu họa tiết"));
}

void setOpacity(DocumentModel& m, int page, const QString& id, double o, int key) {
    m.editPage(page, [&](Page& p) { if (Element* e = findEl(p, id)) e->opacity = o; }, QStringLiteral("Độ mờ"), key);
}

void reorder(DocumentModel& m, int page, const QString& id, int delta) {
    m.editPage(page, [&](Page& p) {
        int i = -1;
        for (int k = 0; k < p.elements.size(); ++k)
            if (p.elements[k].id == id) i = k;
        if (i < 0) return;
        const int j = std::clamp(i + delta, 0, int(p.elements.size()) - 1);
        p.elements.move(i, j);
    }, QStringLiteral("Đổi thứ tự lớp"));
}

void moveToIndex(DocumentModel& m, int page, const QString& id, int index) {
    m.editPage(page, [&](Page& p) {
        int i = -1;
        for (int k = 0; k < p.elements.size(); ++k)
            if (p.elements[k].id == id) i = k;
        if (i < 0) return;
        p.elements.move(i, std::clamp(index, 0, int(p.elements.size()) - 1));
    }, QStringLiteral("Đổi thứ tự lớp"));
}

void renameElement(DocumentModel& m, int page, const QString& id, const QString& name) {
    m.editPage(page, [&](Page& p) { for (auto& e : p.elements) if (e.id == id) e.name = name.trimmed(); }, QStringLiteral("Đổi tên lớp"));
}

QString layerLabel(const Element& e) {
    if (!e.name.isEmpty()) return e.name;
    if (const auto* t = std::get_if<TextElement>(&e.data)) {
        const QString first = t->text.section('\n', 0, 0).trimmed();
        return first.isEmpty() ? QStringLiteral("Chữ") : first.left(40);
    }
    if (const auto* im = std::get_if<ImageElement>(&e.data))
        return im->path.isEmpty() ? QStringLiteral("Khung ảnh") : QFileInfo(im->path).fileName();
    return QStringLiteral("Decor");
}

void setLocked(DocumentModel& m, int page, const QStringList& ids, bool v) {
    m.editPage(page, [&](Page& p) { for (auto& e : p.elements) if (ids.contains(e.id)) e.locked = v; }, v ? QStringLiteral("Khóa") : QStringLiteral("Mở khóa"));
}

void setHidden(DocumentModel& m, int page, const QStringList& ids, bool v) {
    m.editPage(page, [&](Page& p) { for (auto& e : p.elements) if (ids.contains(e.id)) e.hidden = v; }, v ? QStringLiteral("Ẩn") : QStringLiteral("Hiện"));
}

QString group(DocumentModel& m, int page, const QStringList& ids) {
    const QString g = newId();
    m.editPage(page, [&](Page& p) { for (auto& e : p.elements) if (ids.contains(e.id)) e.groupId = g; }, QStringLiteral("Nhóm"));
    return g;
}

void ungroup(DocumentModel& m, int page, const QStringList& ids) {
    m.editPage(page, [&](Page& p) {
        const QStringList all = expandGroups(p, ids);
        for (auto& e : p.elements) if (all.contains(e.id)) e.groupId.clear();
    }, QStringLiteral("Bỏ nhóm"));
}

QString addElement(DocumentModel& m, int page, Element e) {
    return addElements(m, page, {e}, QStringLiteral("Thêm")).value(0);
}

QStringList addElements(DocumentModel& m, int page, QVector<Element> es, const QString& label) {
    QStringList ids;
    for (auto& e : es) {
        if (e.id.isEmpty()) e.id = newId();
        ids << e.id;
    }
    m.editPage(page, [&](Page& p) { p.elements += es; }, label);
    return ids;
}

void removeElements(DocumentModel& m, int page, const QStringList& ids) {
    m.editPage(page, [&](Page& p) {
        p.elements.erase(std::remove_if(p.elements.begin(), p.elements.end(), [&](const Element& e) { return ids.contains(e.id) && !e.locked; }),
                         p.elements.end());
    }, QStringLiteral("Xóa"));
}

QStringList duplicateElements(DocumentModel& m, int page, const QStringList& ids, QPointF offset) {
    QStringList out;
    if (page < 0 || page >= m.doc().pages.size()) return out;
    QVector<Element> copies;
    QHash<QString, QString> newGroups;
    for (const auto& e : m.doc().pages[page].elements) {
        if (!ids.contains(e.id)) continue;
        Element c = e;
        c.id = newId();
        c.locked = false;
        c.rectMm.translate(offset);
        if (!c.groupId.isEmpty()) {
            if (!newGroups.contains(c.groupId)) newGroups[c.groupId] = newId();
            c.groupId = newGroups[c.groupId];
        }
        copies.append(c);
        out << c.id;
    }
    addElements(m, page, copies, QStringLiteral("Nhân bản"));
    return out;
}

void setBackground(DocumentModel& m, int page, const Background& b) {
    m.editPage(page, [&](Page& p) { p.background = b; }, QStringLiteral("Nền trang"));
}

QStringList selectionUnit(const Page& p, const QString& id) {
    QString g;
    for (const auto& e : p.elements) if (e.id == id) g = e.groupId;
    if (g.isEmpty()) return {id};
    QStringList out;
    for (const auto& e : p.elements) if (e.groupId == g) out << e.id;
    return out;
}

Element scaledElement(const Element& e, QPointF a, double k) {
    Element s = e;
    const QRectF r = e.rectMm;
    s.rectMm = QRectF(a + (r.topLeft() - a) * k, r.size() * k);
    if (auto* t = std::get_if<TextElement>(&s.data)) {
        t->style.sizePt *= k;
        t->style.outlineWidthMm *= k;
        t->style.shadowBlurMm *= k;
        t->style.shadowOffsetMm *= k;
    } else if (auto* im = std::get_if<ImageElement>(&s.data)) {
        im->cornerRadiusMm *= k;
        im->borderMm *= k;
    }
    return s;
}

void scaleElements(DocumentModel& m, int page, const QVector<Element>& originals, QPointF a, double k, int mergeKey) {
    m.editPage(page, [&](Page& p) {
        for (auto& e : p.elements)
            for (const auto& o : originals)
                if (o.id == e.id && !e.locked) e = scaledElement(o, a, k);
    }, QStringLiteral("Thu phóng"), mergeKey);
}

void setTextSizes(DocumentModel& m, int page, const QStringList& ids, double size, int mergeKey) {
    double first = -1;
    for (const auto& e : m.doc().pages[page].elements)
        if (ids.contains(e.id))
            if (auto* t = std::get_if<TextElement>(&e.data)) { first = t->style.sizePt; break; }
    if (first <= 0) return;
    const double k = size / first;
    m.editPage(page, [&](Page& p) {
        for (auto& e : p.elements)
            if (ids.contains(e.id))
                if (auto* t = std::get_if<TextElement>(&e.data)) t->style.sizePt = std::max(1.0, t->style.sizePt * k);
    }, QStringLiteral("Cỡ chữ"), mergeKey);
}

namespace {
struct Unit {
    QStringList ids;
    QRectF rect;
};
QVector<Unit> unitsOf(const Page& p, const QStringList& ids) {
    QVector<Unit> units;
    QHash<QString, int> byGroup;
    for (const auto& e : p.elements) {
        if (!ids.contains(e.id) || e.locked) continue;
        if (!e.groupId.isEmpty() && byGroup.contains(e.groupId)) {
            Unit& u = units[byGroup[e.groupId]];
            u.ids << e.id;
            u.rect = u.rect.united(e.rectMm);
            continue;
        }
        if (!e.groupId.isEmpty()) byGroup[e.groupId] = int(units.size());
        units.push_back({{e.id}, e.rectMm});
    }
    return units;
}
void shiftUnits(DocumentModel& m, int page, const QHash<QString, QPointF>& delta, const QString& label) {
    m.editPage(page, [&](Page& p) {
        for (auto& e : p.elements)
            if (delta.contains(e.id)) e.rectMm.translate(delta.value(e.id));
    }, label);
}
}  // namespace

void alignElements(DocumentModel& m, int page, const QStringList& ids, AlignHow how) {
    const auto units = unitsOf(m.doc().pages[page], ids);
    if (units.size() < 2) return;
    QRectF b;
    for (const auto& u : units) b = b.isNull() ? u.rect : b.united(u.rect);
    QHash<QString, QPointF> delta;
    for (const auto& u : units) {
        QPointF d;
        switch (how) {
            case AlignHow::Left: d.setX(b.left() - u.rect.left()); break;
            case AlignHow::HCenter: d.setX(b.center().x() - u.rect.center().x()); break;
            case AlignHow::Right: d.setX(b.right() - u.rect.right()); break;
            case AlignHow::Top: d.setY(b.top() - u.rect.top()); break;
            case AlignHow::VCenter: d.setY(b.center().y() - u.rect.center().y()); break;
            case AlignHow::Bottom: d.setY(b.bottom() - u.rect.bottom()); break;
        }
        for (const QString& id : u.ids) delta.insert(id, d);
    }
    shiftUnits(m, page, delta, QStringLiteral("Căn đều"));
}

void distributeElements(DocumentModel& m, int page, const QStringList& ids, Qt::Orientation o) {
    auto units = unitsOf(m.doc().pages[page], ids);
    if (units.size() < 3) return;
    const bool h = o == Qt::Horizontal;
    std::sort(units.begin(), units.end(), [h](const Unit& a, const Unit& b) { return h ? a.rect.left() < b.rect.left() : a.rect.top() < b.rect.top(); });
    double total = 0;
    for (const auto& u : units) total += h ? u.rect.width() : u.rect.height();
    const double span = h ? units.last().rect.right() - units.first().rect.left() : units.last().rect.bottom() - units.first().rect.top();
    const double gap = (span - total) / (units.size() - 1);
    double at = h ? units.first().rect.right() + gap : units.first().rect.bottom() + gap;
    QHash<QString, QPointF> delta;
    for (int i = 1; i + 1 < units.size(); ++i) {
        const QRectF r = units[i].rect;
        const QPointF d = h ? QPointF(at - r.left(), 0) : QPointF(0, at - r.top());
        for (const QString& id : units[i].ids) delta.insert(id, d);
        at += (h ? r.width() : r.height()) + gap;
    }
    shiftUnits(m, page, delta, QStringLiteral("Phân bố đều"));
}

void addToPhotoPool(DocumentModel& m, const QStringList& paths) {
    QStringList add;
    for (const QString& p : paths)
        if (!p.isEmpty() && !m.doc().photoPool.contains(p) && !add.contains(p)) add << p;
    if (add.isEmpty()) return;
    m.editDocument([&](Document& d) { d.photoPool += add; }, QStringLiteral("Thêm ảnh vào kho"));
}

void removeFromPhotoPool(DocumentModel& m, const QStringList& paths) {
    m.editDocument([&](Document& d) { for (const QString& p : paths) d.photoPool.removeAll(p); }, QStringLiteral("Bỏ ảnh khỏi kho"));
}

QHash<QString, int> photoUsage(const Document& d) {
    QHash<QString, int> use;
    for (const QString& p : d.photoPool) use.insert(p, 0);
    for (const auto& page : d.pages)
        for (const auto& e : page.elements)
            if (auto* im = std::get_if<ImageElement>(&e.data); im && !im->path.isEmpty()) use[im->path] += 1;
    return use;
}

}  // namespace ni
