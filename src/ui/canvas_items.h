#pragma once
#include <QGraphicsItem>
#include <QImage>
#include "crop.h"
#include "document.h"
#include "image_source.h"

namespace ni {

// Scene units are millimetres. Each item is positioned at its element's center and rotated by the
// element rotation; its local rect is centered on (0,0).
class ElementItem : public QGraphicsItem {
public:
    ElementItem(const Element& e);
    void setGeometryFrom(const Element& e);  // position/rotation changed, content identical
    QRectF boundingRect() const override;
    const QString& elementId() const { return m_el.id; }
    const Element& element() const { return m_el; }
    QRectF localRect() const { return QRectF(-m_el.rectMm.width() / 2, -m_el.rectMm.height() / 2, m_el.rectMm.width(), m_el.rectMm.height()); }

protected:
    Element m_el;
};

class FrameItem : public ElementItem {
public:
    FrameItem(const Element& e, ImageProvider* prov);
    void paint(QPainter*, const QStyleOptionGraphicsItem*, QWidget*) override;
    ResolutionLevel resolutionLevel() const { return m_level; }
    bool hasImage() const { return !m_proxy.isNull(); }
    bool missing() const { return m_missing; }
    // Crop-mode overlay: draw the whole image faintly outside the frame.
    void setShowFullImage(bool on) { m_showFull = on; update(); }
    QImage proxy() const { return m_proxy; }

private:
    QImage m_proxy;
    ResolutionLevel m_level = ResolutionLevel::Ok;
    bool m_missing = false;
    bool m_showFull = false;
};

class TextItem : public ElementItem {
public:
    TextItem(const Element& e, const CoupleInfo& couple);
    void paint(QPainter*, const QStyleOptionGraphicsItem*, QWidget*) override;
    QRectF boundingRect() const override;
    QString displayText() const;
    int renderCount() const { return m_renders; }

private:
    CoupleInfo m_couple;
    int m_renders = 0;
    QImage m_cache;
    double m_cacheScale = 0;
    double pad() const;
};

class DecorationItem : public ElementItem {
public:
    DecorationItem(const Element& e, const QString& assetsDir);
    void paint(QPainter*, const QStyleOptionGraphicsItem*, QWidget*) override;

private:
    QImage m_image;
};

}  // namespace ni
