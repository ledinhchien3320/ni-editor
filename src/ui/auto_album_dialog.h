#pragma once
#include <QDialog>
#include <QHash>
#include <QThreadPool>
#include <QTimer>
#include "album_planner.h"

class QButtonGroup;
class QCheckBox;
class QComboBox;
class QHBoxLayout;
class QLabel;
class QPushButton;
class QSpinBox;
class QToolButton;

namespace ni {

class ImageProvider;

// The album as a row of bars: one per spread, height = photos, colour = chapter; ★ marks a hero spread,
// grey a black-and-white one. Chapter times under the bars.
class RhythmStrip : public QWidget {
    Q_OBJECT
public:
    explicit RhythmStrip(QWidget* parent = nullptr);
    void setPlan(const AlbumPlan&);
    int barCount() const { return int(m_plan.spreads.size()); }
    QSize sizeHint() const override { return {560, 150}; }
    static QColor chapterColor(int chapter);

protected:
    void paintEvent(QPaintEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;

private:
    QRectF barRect(int i) const;
    AlbumPlan m_plan;
};

// "Dàn album": options on the left, the album's shape live on the right (numbers, rhythm, first spreads
// drawn with the real photos). The planner runs on every change; the preview pictures render in the background.
class AutoAlbumDialog : public QDialog {
    Q_OBJECT
public:
    AutoAlbumDialog(const TemplateLibrary*, const DocSettings&, ImageProvider*, QWidget* parent = nullptr);
    ~AutoAlbumDialog() override;
    void setPhotos(const QVector<AlbumPhoto>&);
    void loadPhotos(const QStringList& paths);  // reads time, stars and B&W in the background
    int photoCount() const { return int(m_photos.size()); }
    AlbumOptions options() const;
    bool appendMode() const;
    AlbumPlan plan() const { return m_plan; }

private:
    void replan();
    void schedulePreviews();
    QWidget* buildOptions();
    QWidget* buildPreview();
    const TemplateLibrary* m_lib;
    DocSettings m_settings;
    ImageProvider* m_prov;
    QVector<AlbumPhoto> m_photos;
    AlbumPlan m_plan;
    QThreadPool m_pool;
    QTimer m_previewTimer;
    int m_generation = 0;

    QButtonGroup* m_mode = nullptr;
    QButtonGroup* m_density = nullptr;
    QCheckBox* m_spreadsAuto = nullptr;
    QSpinBox* m_spreads = nullptr;
    QSpinBox* m_minPer = nullptr;
    QSpinBox* m_maxPer = nullptr;
    QComboBox* m_order = nullptr;
    QCheckBox* m_chapters = nullptr;
    QSpinBox* m_gap = nullptr;
    QCheckBox* m_mono = nullptr;
    QCheckBox* m_hero = nullptr;
    QSpinBox* m_heroStars = nullptr;
    QCheckBox* m_openers = nullptr;
    QLabel* m_statSpreads = nullptr;
    QLabel* m_statPages = nullptr;
    QLabel* m_statPer = nullptr;
    QLabel* m_statChapters = nullptr;
    QLabel* m_subtitle = nullptr;
    QLabel* m_notes = nullptr;
    QLabel* m_chapterList = nullptr;
    RhythmStrip* m_rhythm = nullptr;
    QHBoxLayout* m_previewRow = nullptr;
    QList<QLabel*> m_previewTiles;
    QPushButton* m_apply = nullptr;
};

}  // namespace ni
