#pragma once
#include <QScrollArea>
#include "document_model.h"
#include "font_library.h"
#include "image_source.h"

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QGroupBox;
class QLabel;
class QPlainTextEdit;
class QPushButton;

namespace ni {

class FontPicker;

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

private:
    void refresh();
    const Element* current() const;
    int key(int field);
    void editCurrent(int field, const std::function<void(Element&)>& fn, const QString& label);
    QDoubleSpinBox* spin(const QString& name, double min, double max, double step, int decimals, const QString& suffix);
    QPushButton* colorButton(const QString& name);
    void setButtonColor(QPushButton*, const QColor&);

    DocumentModel* m_model = nullptr;
    FontLibrary* m_fonts;
    ImageProvider* m_prov;
    int m_page = 0;
    QStringList m_ids;
    int m_session = 0, m_lastField = -1;
    bool m_updating = false;

    QGroupBox *m_geomBox, *m_textBox, *m_imageBox, *m_decoBox, *m_pageBox;
    QLabel* m_hint;
    QDoubleSpinBox *m_x, *m_y, *m_w, *m_h, *m_rot, *m_opacity;
    QCheckBox *m_lock, *m_hide;
    QPlainTextEdit* m_text;
    QPushButton* m_fontBtn;
    FontPicker* m_picker;
    QWidget* m_pickerPopup;
    QDoubleSpinBox *m_size, *m_spacing, *m_lineH, *m_shadowBlur, *m_outlineW;
    QPushButton *m_color, *m_shadowColor, *m_outlineColor;
    QComboBox* m_align;
    QCheckBox *m_upper, *m_shadow, *m_outline, *m_fit;
    QDoubleSpinBox *m_radius, *m_border;
    QPushButton* m_borderColor;
    QPushButton* m_tint;
    QPushButton* m_bgColor;
    QComboBox* m_texture;
};

}  // namespace ni
