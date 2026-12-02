#pragma once
#include <QColor>
#include <QWidget>

class QLineEdit;
class QSpinBox;
class QToolButton;
class QGridLayout;

namespace ni {

// Full colour picker: saturation/value square, hue and alpha bars, HEX and RGB fields, eyedropper,
// studio palette and recently used colours (persisted).
class ColorPicker : public QWidget {
    Q_OBJECT
public:
    explicit ColorPicker(QWidget* parent = nullptr);
    void setColor(const QColor&);
    QColor color() const { return m_color; }
    static QList<QColor> recentColors();
    static void pushRecent(const QColor&);
    static QList<QColor> studioPalette();

signals:
    void colorChanged(const QColor&);    // live while dragging
    void colorCommitted(const QColor&);  // released / typed / swatch picked

protected:
    bool eventFilter(QObject*, QEvent*) override;

private:
    void apply(const QColor&, bool commit, bool fromFields = false);
    void syncFields();
    void rebuildRecent();
    void startEyedropper();

    QColor m_color{Qt::white};
    QWidget* m_sv;
    QWidget* m_hue;
    QWidget* m_alpha;
    QWidget* m_preview;
    QLineEdit* m_hex;
    QSpinBox *m_r, *m_g, *m_b, *m_a;
    QGridLayout* m_recentGrid;
    bool m_picking = false;
    friend class SvSquare;
    friend class HueBar;
    friend class AlphaBar;
};

// Swatch + HEX field; the swatch opens a ColorPicker popup. colorEdited(final=false) while dragging.
class ColorField : public QWidget {
    Q_OBJECT
public:
    explicit ColorField(const QString& name, QWidget* parent = nullptr);
    void setColor(const QColor&);
    QColor color() const { return m_color; }

signals:
    void colorEdited(const QColor&, bool final);

private:
    void paintSwatch();
    QColor m_color;
    QToolButton* m_swatch;
    QLineEdit* m_hex;
    QWidget* m_popup = nullptr;
    ColorPicker* m_picker = nullptr;
};

QColor parseHexColor(const QString&, bool* ok = nullptr);

}  // namespace ni
