#pragma once
#include <QThreadPool>
#include <QWidget>
#include "document.h"
#include "template.h"

class QLabel;
class QListWidget;

namespace ni {

class ImageProvider;

// "Gợi ý bố cục" under the canvas: layouts with as many frames as the page has photos, each drawn with those
// photos. Hover = preview on the canvas, click = apply.
class LayoutSuggestionBar : public QWidget {
    Q_OBJECT
public:
    LayoutSuggestionBar(const TemplateLibrary*, ImageProvider*, QWidget* parent = nullptr);
    ~LayoutSuggestionBar() override;
    void setPage(const Document&, int page);
    int count() const;
    QString idAt(int row) const;
    int renderedCount() const { return m_rendered; }
    void stop();  // waits for the thumbnail jobs (call before the image provider goes away)

signals:
    void hovered(const QString& templateId);
    void left();
    void activated(const QString& templateId);

protected:
    bool eventFilter(QObject*, QEvent*) override;

private:
    const TemplateLibrary* m_lib;
    ImageProvider* m_prov;
    QListWidget* m_list;
    QLabel* m_title;
    QThreadPool m_pool;
    int m_generation = 0;
    int m_rendered = 0;
    QString m_key;
};

}  // namespace ni
