#pragma once
#include <QFrame>
#include "document_model.h"
#include "font_library.h"

class QDoubleSpinBox;
class QPushButton;
class QToolButton;

namespace ni {

class CanvasView;
class ColorField;
class FontPicker;

// Canva-style toolbar that floats just above (or below) the selected text on the canvas:
// font, size − / +, colour, alignment and capitals without leaving the photo.
class FloatingTextBar : public QFrame {
    Q_OBJECT
public:
    FloatingTextBar(CanvasView*, const FontLibrary*);
    void setModel(DocumentModel*);
    void sync();  // re-read the selection and reposition

private:
    QStringList textIds() const;
    const TextElement* firstText() const;
    void editStyle(const std::function<void(TextStyle&)>&, const QString& label, int mergeKey = -1);
    void reposition();

    CanvasView* m_view;
    DocumentModel* m_model = nullptr;
    QPushButton* m_font;
    QDoubleSpinBox* m_size;
    ColorField* m_color;
    QToolButton* m_align;
    QToolButton* m_upper;
    QWidget* m_popup;
    FontPicker* m_picker;
    bool m_updating = false;
    int m_key = 70000;
};

}  // namespace ni
