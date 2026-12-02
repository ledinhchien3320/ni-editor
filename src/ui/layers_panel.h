#pragma once
#include <QWidget>

class QListWidget;

namespace ni {

class DocumentModel;

// Layers of the current page, top layer first: rename (double-click), show/hide, lock, drag to reorder.
class LayersPanel : public QWidget {
    Q_OBJECT
public:
    explicit LayersPanel(QWidget* parent = nullptr);
    void setModel(DocumentModel*);
    void setPage(int page);
    void setSelection(const QStringList& ids);  // from the canvas; does not emit selectionRequested
    QString idAt(int row) const;
    QString labelAt(int row) const;
    void moveRow(int from, int to);  // list rows (0 = top layer)

signals:
    void selectionRequested(const QStringList& ids);

private:
    void rebuild();
    void startRename(int row);
    DocumentModel* m_model = nullptr;
    int m_page = 0;
    QListWidget* m_list;
    QStringList m_selection;
    bool m_syncing = false;
};

}  // namespace ni
