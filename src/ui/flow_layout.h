#pragma once
#include <QLayout>
#include <QList>

namespace ni {

// Lays children out left to right and wraps to the next row when the width runs out (chips, tags).
class FlowLayout : public QLayout {
public:
    explicit FlowLayout(QWidget* parent = nullptr, int spacing = 4) : QLayout(parent), m_space(spacing) { setContentsMargins(0, 0, 0, 0); }
    ~FlowLayout() override { while (QLayoutItem* i = takeAt(0)) delete i; }
    void addItem(QLayoutItem* i) override { m_items << i; }
    int count() const override { return int(m_items.size()); }
    QLayoutItem* itemAt(int i) const override { return m_items.value(i); }
    QLayoutItem* takeAt(int i) override { return i >= 0 && i < m_items.size() ? m_items.takeAt(i) : nullptr; }
    Qt::Orientations expandingDirections() const override { return {}; }
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int w) const override { return doLayout(QRect(0, 0, w, 0), true); }
    void setGeometry(const QRect& r) override { QLayout::setGeometry(r); doLayout(r, false); }
    QSize sizeHint() const override { return minimumSize(); }
    QSize minimumSize() const override {
        QSize s;
        for (auto* i : m_items) s = s.expandedTo(i->minimumSize());
        return s;
    }

private:
    int doLayout(const QRect& r, bool test) const {
        int x = r.x(), y = r.y(), line = 0;
        for (auto* i : m_items) {
            const QSize sz = i->sizeHint();
            if (x + sz.width() > r.right() + 1 && line > 0) {
                x = r.x();
                y += line + m_space;
                line = 0;
            }
            if (!test) i->setGeometry(QRect(QPoint(x, y), sz));
            x += sz.width() + m_space;
            line = std::max(line, sz.height());
        }
        return y + line - r.y();
    }
    QList<QLayoutItem*> m_items;
    int m_space;
};

}  // namespace ni
