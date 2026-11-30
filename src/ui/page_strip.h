#pragma once
#include <QWidget>
#include "document_model.h"
#include "image_source.h"

class QListWidget;
class QTimer;

namespace ni {

class PageStrip : public QWidget {
    Q_OBJECT
public:
    PageStrip(DocumentModel*, ImageProvider*, QWidget* parent = nullptr);
    void setModel(DocumentModel*);
    int pageCount() const;
    void setCurrentPage(int);
    void movePage(int from, int to);
    void addPage();
    void duplicatePage(int);
    void deletePage(int);

signals:
    void pageSelected(int page);

private:
    void rebuild();
    void refreshThumb(int page);
    DocumentModel* m_model = nullptr;
    ImageProvider* m_prov;
    QListWidget* m_list;
    QTimer* m_debounce;
    QSet<int> m_dirty;
};

}  // namespace ni
