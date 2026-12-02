#pragma once
#include <QScrollArea>
#include "document_model.h"
#include "font_library.h"
#include "image_source.h"

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QToolButton;
class QVBoxLayout;

namespace ni {

class ColorField;
class FontPicker;

// Right-hand inspector: every property visible at once (no collapsed groups), numbers editable by typing,
// by the slider next to them or by dragging the field's label.
class PropertiesPanel : public QScrollArea {
    Q_OBJECT
public:
    PropertiesPanel(DocumentModel*, FontLibrary*, ImageProvider*, QWidget* parent = nullptr);
    void setModel(DocumentModel*);
    void setSelection(int page, const QStringList& ids);

protected:
    bool eventFilter(QObject*, QEvent*) override;

signals:
    void requestCropTool(const QString& id);
    void requestReplaceImage(const QString& id);
    void requestBlurredBackground();
    void selectionReplaced(const QStringList& ids);  // after group / ungroup / duplicate / delete from the header

private:
    void refresh();
    const Element* current() const;
    QVector<Element> selectedElements() const;
    QRectF selectionBounds() const;
    int key(int field);
    void editCurrent(int field, const std::function<void(Element&)>& fn, const QString& label);
    void editText(int field, const std::function<void(TextStyle&)>& fn, const QString& label);
    QDoubleSpinBox* spin(const QString& name, double min, double max, double step, int decimals, const QString& suffix);
    QWidget* field(const QString& label, QDoubleSpinBox*, QWidget* trailing = nullptr);
    QWidget* sliderField(const QString& label, QDoubleSpinBox*, double sliderMin, double sliderMax);
    QLabel* section(QVBoxLayout*, const QString& title);
    void alignToPage(int how);  // 0 left 1 centre 2 right 3 top 4 middle 5 bottom

    DocumentModel* m_model = nullptr;
    FontLibrary* m_fonts;
    ImageProvider* m_prov;
    int m_page = 0;
    QStringList m_ids;
    int m_session = 0, m_lastField = -1;
    bool m_updating = false;

    QLabel* m_title;
    QWidget* m_actions;
    QToolButton *m_groupBtn, *m_ungroupBtn, *m_lockBtn, *m_hideBtn;
    QWidget *m_geom, *m_single, *m_multi, *m_textSec, *m_effectSec, *m_imageSec, *m_decoSec, *m_pageSec, *m_empty;
    QDoubleSpinBox *m_x, *m_y, *m_w, *m_h, *m_rot, *m_opacity, *m_gx, *m_gy, *m_groupScale;
    QToolButton* m_ratio;
    QPlainTextEdit* m_text;
    QPushButton* m_fontBtn;
    QComboBox* m_weight;
    FontPicker* m_picker;
    QWidget* m_pickerPopup;
    QDoubleSpinBox *m_size, *m_spacing, *m_lineH, *m_shadowBlur, *m_shadowDx, *m_shadowDy, *m_outlineW;
    ColorField *m_color, *m_shadowColor, *m_outlineColor, *m_borderColor, *m_tint, *m_bgColor;
    QToolButton *m_alignL, *m_alignC, *m_alignR, *m_upper;
    QCheckBox *m_shadow, *m_outline, *m_fit;
    QDoubleSpinBox *m_radius, *m_border;
    QComboBox* m_texture;
};

}  // namespace ni
