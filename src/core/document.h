#pragma once
#include <QColor>
#include <QPointF>
#include <QRectF>
#include <QSizeF>
#include <QString>
#include <QVector>
#include <variant>
#include "units.h"

namespace ni {

struct CropState {
    double scale = 1.0;
    QPointF center{0.5, 0.5};
    double rotationDeg = 0;
    bool flipH = false, flipV = false;
    bool userAdjusted = false;
};

struct ImageElement {
    QString path;
    CropState crop;
    double cornerRadiusMm = 0;
    double borderMm = 0;
    QColor borderColor = Qt::white;
};

struct TextStyle {
    QString family;
    QString styleName;
    double sizePt = 24;
    QColor color = Qt::black;
    double letterSpacingPct = 0;
    double lineHeight = 1.2;
    Qt::Alignment align = Qt::AlignHCenter;
    bool uppercase = false;
    bool shadow = false;
    QColor shadowColor{0, 0, 0, 128};
    double shadowBlurMm = 1.0;
    QPointF shadowOffsetMm{0.5, 0.5};
    bool outline = false;
    QColor outlineColor = Qt::white;
    double outlineWidthMm = 0.3;
    bool fitToBox = false;  // shrink the font until the text fits its box
};

struct TextElement {
    QString text;
    TextStyle style;
};

struct DecorationElement {
    QString svgId;
    QColor tint;
};

enum class ElementKind { Image, Text, Decoration };

struct Element {
    QString id;
    ElementKind kind = ElementKind::Image;
    QRectF rectMm;
    double rotationDeg = 0;
    double opacity = 1;
    bool locked = false, hidden = false;
    QString groupId;
    QString name;  // optional label in the layers panel
    std::variant<ImageElement, TextElement, DecorationElement> data;
};

struct Background {
    enum Kind { Color, BlurredImage, Texture } kind = Color;
    QColor color = Qt::white;
    QString imagePath;
    QString textureId;
    double blurRadiusMm = 8;
};

struct Page {
    QString id;
    Background background;
    QVector<Element> elements;  // z-order = index (0 = bottom)
};

struct DocSettings {
    DocKind kind = DocKind::Collage;
    QSizeF pageSizeMm;
    bool spread = false;
    double bleedMm = 0;
    double safeMarginMm = 5;
    int dpi = 300;
};

inline const QString kDefaultStudio = QStringLiteral("NAMITALY STUDIO");
inline const QString kDefaultSet = QStringLiteral("GLOW HOUSE");

struct CoupleInfo {
    QString bride, groom, date, venue;
    // Studio branding shown by {{studio}} / {{set}}; an empty value hides the brand line.
    QString studio = kDefaultStudio;
    QString brandSet = kDefaultSet;
};

struct LogoSettings {
    bool enabled = false;
    QString path;
    QPointF posNorm{0.9, 0.92};
    double widthMm = 30;
    double opacity = 0.8;
};

struct Document {
    DocSettings settings;
    QVector<Page> pages;
    CoupleInfo couple;
    LogoSettings logo;
    QStringList photoPool;  // album: every photo brought in, placed or not ("Kho ảnh")
    QString filePath;

    QSizeF canvasSizeMm() const;
    Element* findElement(int page, const QString& id);
};

QString newId();

}  // namespace ni
