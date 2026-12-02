#pragma once
#include <QThreadPool>
#include <QWidget>
#include "image_source.h"

class QLabel;
class QListWidget;
class QListWidgetItem;
class QMimeData;
class QPushButton;

namespace ni {

// Bottom filmstrip of the photos being decorated: drop photos or folders in, click one to open it,
// "Lưu & ảnh tiếp" to export it in the background and move on, "Đồng bộ" to give selected photos the same decor.
class PhotoTrayWidget : public QWidget {
    Q_OBJECT
public:
    explicit PhotoTrayWidget(ImageProvider*, QWidget* parent = nullptr);
    ~PhotoTrayWidget() override;
    void stopThumbnails();  // must run before the ImageProvider goes away

    QStringList photos() const;
    QStringList addPhotos(const QStringList& photoPaths);  // returns the ones that were new
    QString currentPhoto() const { return m_current; }
    void setCurrentPhoto(const QString&);
    QString nextAfter(const QString&) const;  // next photo that is not done yet, else simply the next one
    QStringList selectedForSync() const;
    void refreshStatus(const QString& photo);
    void setPendingExports(int);
    bool handleMime(const QMimeData*);  // true if it contained photos

signals:
    void photosAdded(const QStringList& photos);
    void photoActivated(const QString& photo);
    void saveAndNextRequested();
    void syncRequested(const QStringList& photos);
    void addRequested();

protected:
    void dragEnterEvent(QDragEnterEvent*) override;
    void dropEvent(QDropEvent*) override;

private:
    QListWidgetItem* itemFor(const QString&) const;
    void loadThumb(const QString& photo);
    void updateSummary();

    ImageProvider* m_prov;
    QListWidget* m_list;
    QLabel* m_summary;
    QLabel* m_pending;
    QLabel* m_empty;
    QPushButton* m_sync;
    QPushButton* m_next;
    QString m_current;
    QThreadPool m_thumbs;
};

}  // namespace ni
