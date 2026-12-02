#pragma once
#include <QWidget>

class QListWidget;

namespace ni {

// First screen: drop photos to start decorating, quick-start cards for each kind of design, recent files.
class WelcomeScreen : public QWidget {
    Q_OBJECT
public:
    explicit WelcomeScreen(QWidget* parent = nullptr);
    void refreshRecent();

signals:
    void photosDropped(const QStringList& paths);  // files and/or folders, not yet filtered
    void choosePhotosRequested();
    void chooseFolderRequested();
    void newDesignRequested(const QString& kind);  // collage | social | album-25x30 | album-30x40 | custom
    void openFileRequested(const QString& path);   // empty = show the open dialog

protected:
    void dragEnterEvent(QDragEnterEvent*) override;
    void dragLeaveEvent(QDragLeaveEvent*) override;
    void dropEvent(QDropEvent*) override;

private:
    QWidget* m_drop;
    QListWidget* m_recent;
};

void addRecentFile(const QString& path);
QStringList recentFiles();

}  // namespace ni
