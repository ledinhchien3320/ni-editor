#pragma once
#include <QHash>
#include <QQueue>
#include <QWidget>
#include "image_source.h"
#include "template.h"

class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QStackedWidget;
class QTimer;
class QToolButton;
class QHBoxLayout;

namespace ni {

// Left panel library: layouts (collage / social / album / mine), text decor sorted by style, ornaments and favourites,
// with search, filter chips, a favourite star and a live preview while hovering an item.
class TemplateBrowser : public QWidget {
    Q_OBJECT
public:
    TemplateBrowser(TemplateLibrary*, ImageProvider*, QWidget* parent = nullptr);
    void reload();                         // after the library changed (e.g. a user template was saved)
    void setImageCountFilter(int count);   // 0 = all
    void setStyleFilter(const QString& s); // text styles; empty = all
    int tabCount(const QString& kind) const;
    void showKind(const QString& kind);    // text | collage | social | album | user | decor | favorites
    // Album templates are limited to the document's spread mode and closest size; other kinds are sorted by aspect match.
    void setDocumentShape(double canvasAspect, bool spread);
    QStringList itemIds(const QString& kind) const;
    bool isFavorite(const QString& id) const;
    void toggleFavorite(const QString& id);
    static QString thumbKey(const Template&);
    static QStringList styleOrder();
    static constexpr const char* kMime = "application/x-ni-template";

signals:
    void applyTemplate(const QString& id);
    void insertTextDecor(const QString& id);
    void insertDecoration(const QString& svgId);
    void previewRequested(const QString& id);
    void previewCleared();

protected:
    bool eventFilter(QObject*, QEvent*) override;

private:
    void fill();
    void pumpThumbs();
    void updateChips();
    bool matches(const Template&) const;
    QListWidget* makeList(const QString& kind);
    void activate(QListWidgetItem*);

    TemplateLibrary* m_lib;
    ImageProvider* m_prov;
    QLabel* m_title;
    QLineEdit* m_search;
    QWidget* m_chips;
    QHBoxLayout* m_chipLay;
    QComboBox* m_count;
    QStackedWidget* m_stack;
    QHash<QString, QListWidget*> m_lists;
    QString m_kind = "text";
    QQueue<QListWidgetItem*> m_pending;
    QTimer* m_timer;
    QTimer* m_hover;
    QTimer* m_searchDelay;
    QString m_hoverId;
    int m_filter = 0;
    QString m_style;
    double m_aspect = 0;
    bool m_spread = false;
};

}  // namespace ni
