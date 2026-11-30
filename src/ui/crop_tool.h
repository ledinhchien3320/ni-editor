#pragma once
#include <QDialog>
#include <QImage>
#include "document.h"
#include "document_model.h"
#include "image_source.h"

class QComboBox;
class QDoubleSpinBox;
class QSlider;
class QPushButton;

namespace ni {

class CropCanvas;

class CropToolDialog : public QDialog {
    Q_OBJECT
public:
    enum Ratio { RatioFree, Ratio1x1, Ratio4x5, Ratio2x3, Ratio3x4, Ratio16x9, Ratio9x16, RatioFrame, RatioCustom };
    CropToolDialog(const ImageElement&, QSizeF frameMm, ImageProvider*, QWidget* parent = nullptr);

    void setRatioPreset(Ratio);
    void setCustomRatio(double w, double h);
    void setFlip(bool h, bool v);
    void setStraighten(double degrees);
    void setCropRectPx(const QRectF& r);  // in proxy pixels
    void reset();

    CropState resultCrop() const;
    QSizeF resultFrameMm() const;
    QRectF cropRectPx() const { return m_rect; }
    QSize imageSizePx() const { return m_img.size(); }
    Ratio ratio() const { return m_ratio; }
    QTransform previewRotation() const;  // rotation applied to the image in the dialog preview

private:
    double targetAspect() const;  // 0 = free
    void applyAspect();
    void syncUi();
    friend class CropCanvas;

    ImageElement m_el;
    QSizeF m_frameMm;
    QImage m_img;
    QRectF m_rect;
    Ratio m_ratio = RatioFrame;
    double m_customW = 3, m_customH = 2;
    bool m_flipH = false, m_flipV = false;
    double m_angle = 0;

    CropCanvas* m_canvas = nullptr;
    QComboBox* m_ratioBox = nullptr;
    QDoubleSpinBox *m_cw = nullptr, *m_ch = nullptr;
    QSlider* m_straighten = nullptr;
    QPushButton *m_flipHBtn = nullptr, *m_flipVBtn = nullptr;
};

// Applies the dialog's result to an image element: frame takes the crop aspect (keeping its area and center,
// unless the ratio is "frame"); for photo-decor documents the "base" photo crop also resizes the page.
void applyCropTool(DocumentModel&, int page, const QString& elementId, const CropToolDialog&, ImageProvider&, DocKind);

}  // namespace ni
