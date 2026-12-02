#pragma once
#include <QHash>
#include <QThreadPool>
#include <QWidget>
#include "document.h"

class QButtonGroup;
class QLabel;
class QListWidget;
class QMimeData;
class QPushButton;

namespace ni {

class ImageProvider;

// "Kho ảnh" for albums: every photo brought into the album, newest layout state at a glance — used photos fade and
// carry how many times they appear, stars from Bridge show, filters for what is left. Drag a photo onto a frame,
// or lay out what is shown with "Dàn album".
class PhotoPoolPanel : public QWidget {
    Q_OBJECT
public:
    enum Filter { All, Unused, Used, Starred };
    explicit PhotoPoolPanel(ImageProvider*, QWidget* parent = nullptr);
    ~PhotoPoolPanel() override;
    void setDocument(const Document&);
    void setFilter(Filter);
    QStringList visiblePhotos() const;
    int usageOf(const QString& path) const { return m_usage.value(path); }
    QMimeData* mimeForSelection() const;  // caller owns
    bool handleMime(const QMimeData*);    // photos dropped in → photosDropped
    void stop();

signals:
    void addRequested();
    void photosDropped(const QStringList& photos);
    void autoAlbumRequested(const QStringList& photos);

protected:
    void dragEnterEvent(QDragEnterEvent*) override;
    void dropEvent(QDropEvent*) override;

private:
    void rebuild();
    void loadMeta(const QStringList& paths);
    ImageProvider* m_prov;
    QStringList m_pool;
    QHash<QString, int> m_usage;
    QHash<QString, int> m_rating;
    QHash<QString, QPixmap> m_thumbs;
    Filter m_filter = All;
    QListWidget* m_list;
    QLabel* m_summary;
    QPushButton* m_auto;
    QButtonGroup* m_filters;
    QThreadPool m_pool_;
    int m_generation = 0;
};

}  // namespace ni
