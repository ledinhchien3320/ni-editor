#pragma once
#include <QJsonObject>
#include <QStringList>
#include <QVector>
#include <optional>
#include "document.h"
#include "image_source.h"

namespace ni {

class FaceDetector;
class FontLibrary;

// All rects are normalized (0..1) to the page canvas (whole spread for spread templates);
// for kind "text" they are normalized to the decor's own box.
struct TemplateFrame {
    QRectF rect;
    QString orientation = QStringLiteral("any");  // portrait | landscape | any
    double rotation = 0;
    double cornerRadius = 0;  // fraction of the frame's short side
    double border = 0;        // fraction of the frame's short side
    QColor borderColor = Qt::white;
};
struct TemplateText {
    QRectF rect;
    double rotation = 0;
    QString text;
    TextStyle style;
    double sizeRel = 0.05;  // font size as a fraction of the page (or decor box) height
    double outlineRel = 0;  // >0: outline width as a fraction of the box height (hollow letters scale with the decor)
};
struct TemplateDeco {
    QString svg;
    QRectF rect;
    double rotation = 0;
    QColor tint;
};
struct Template {
    QString id, kind, name;  // kind: text | collage | social | album
    QStringList tags;
    double aspect = 1.0;
    bool spread = false;
    int imageCount = 0;
    Background background;
    QVector<TemplateFrame> frames;
    QVector<TemplateText> texts;
    QVector<TemplateDeco> decorations;
    bool userMade = false;
};

std::optional<Template> parseTemplate(const QJsonObject&, QString* error);
QJsonObject templateToJson(const Template&);
// Shape of a text decor's composition (alignment, part positions, rotation, outline) — same recipe, same signature.
QString layoutSignature(const Template&);
// Keeps the order of first appearance but alternates layout shapes, so neighbouring tiles look different.
QVector<const Template*> interleaveByLayout(const QVector<const Template*>&);

class TemplateLibrary {
public:
    int loadDir(const QString& dir, QStringList* errors);  // recursive; returns number loaded
    void add(const Template&);
    QVector<const Template*> query(const QString& kind, std::optional<int> imageCount = {}, std::optional<double> aspect = {}) const;
    const Template* byId(const QString&) const;
    int size() const { return int(m_templates.size()); }

private:
    std::vector<Template> m_templates;
};

void applyTemplate(Page&, const DocSettings&, const Template&, const QStringList& imagePaths, ImageProvider&, FaceDetector*);
QVector<Element> placeTextDecor(const Template& textTpl, const QRectF& targetBoxMm, double pageHeightMm);
Template templateFromPage(const Page&, const DocSettings&, const QString& name);
QString userTemplateDir();
bool saveUserTemplate(const Template&, QString* error);

// Renders a template filled with neutral placeholder photos (implemented in template_thumb.cpp).
QImage renderTemplateThumb(const Template&, QSize, ImageProvider&, const QString& placeholderDir);

}  // namespace ni
