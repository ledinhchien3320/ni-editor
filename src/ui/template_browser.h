#pragma once
#include <QHash>
#include <QQueue>
#include <QWidget>
#include "image_source.h"
#include "template.h"

class QComboBox;
class QListWidget;
class QListWidgetItem;
class QTabWidget;
class QTimer;

namespace ni {

class TemplateBrowser : public QWidget {
    Q_OBJECT
public:
    TemplateBrowser(TemplateLibrary*, ImageProvider*, QWidget* parent = nullptr);
    void reload();  // after the library changed (e.g. a user template was saved)
    void setImageCountFilter(int count);  // 0 = all
    int tabCount(const QString& kind) const;
    void showKind(const QString& kind);
    // Album templates are limited to the document's spread mode and closest size; other kinds are sorted by aspect match.
    void setDocumentShape(double canvasAspect, bool spread);
    QStringList itemIds(const QString& kind) const;
    static constexpr const char* kMime = "application/x-ni-template";

signals:
    void applyTemplate(const QString& id);
    void insertTextDecor(const QString& id);

private:
    void fill();
    void pumpThumbs();
    QString thumbPath(const Template&) const;

    TemplateLibrary* m_lib;
    ImageProvider* m_prov;
    QTabWidget* m_tabs;
    QComboBox* m_count;
    QHash<QString, QListWidget*> m_lists;  // kind -> list ("user" for user templates)
    QQueue<QListWidgetItem*> m_pending;
    QTimer* m_timer;
    int m_filter = 0;
    double m_aspect = 0;
    bool m_spread = false;
};

}  // namespace ni
