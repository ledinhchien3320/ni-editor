#pragma once
#include <QDialog>
#include "document.h"
#include "document_model.h"
#include "exporter.h"
class QPushButton;
class QMimeData;

class QButtonGroup;
class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QSpinBox;
class QStackedWidget;

namespace ni {

class NewDocumentDialog : public QDialog {
    Q_OBJECT
public:
    explicit NewDocumentDialog(QWidget* parent = nullptr);
    void selectAlbum(const QString& size /* "25x30" | "30x40" */, bool portrait, bool spread, int pages);
    void selectSocial(const QString& presetId);
    void selectCollage(const QString& presetId);
    void selectPhotoDecor(const QString& photoPath);
    void selectCustom(QSizeF cm, int dpi, double bleedMm, int pages);
    Document document() const;

private:
    QStackedWidget* m_stack;
    QListWidget* m_kinds;
    QComboBox *m_albumSize, *m_socialSize, *m_collageSize;
    QCheckBox *m_portrait, *m_spread;
    QSpinBox *m_albumPages, *m_customPages, *m_customDpi;
    QDoubleSpinBox *m_customW, *m_customH, *m_customBleed;
    QLineEdit* m_photo;
};

class CoupleInfoDialog : public QDialog {
    Q_OBJECT
public:
    CoupleInfoDialog(const CoupleInfo&, QWidget* parent = nullptr);
    CoupleInfo info() const;

private:
    QLineEdit *m_bride, *m_groom, *m_date, *m_venue, *m_studio, *m_set;
};

class LogoDialog : public QDialog {
    Q_OBJECT
public:
    LogoDialog(const LogoSettings&, QWidget* parent = nullptr);
    LogoSettings settings() const;

private:
    QCheckBox* m_enabled;
    QLineEdit* m_path;
    QComboBox* m_pos;
    QDoubleSpinBox *m_width, *m_opacity;
};

class ExportDialog : public QDialog {
    Q_OBJECT
public:
    ExportDialog(const Document&, int currentPage, QWidget* parent = nullptr);
    ExportSettings settings() const;

private:
    void updatePreview();
    const Document& m_doc;
    int m_current;
    QComboBox *m_format, *m_color, *m_scale, *m_pages;
    QSpinBox* m_quality;
    QCheckBox* m_bleed;
    QLineEdit *m_range, *m_dir, *m_pattern;
    QLabel* m_preview;
    QString m_icc;
};

// "Xuất nhiều thiết kế": a list of .nidesign files (add files, a folder, or drop them in), one output folder,
// and an optional file type that overrides each design's own default.
class BatchExportDialog : public QDialog {
    Q_OBJECT
public:
    explicit BatchExportDialog(const QStringList& designs, QWidget* parent = nullptr);
    void addDesigns(const QStringList& pathsOrFolders);
    QStringList designs() const;
    std::optional<ExportFormat> format() const;
    QString outputDir() const;
    bool handleMime(const QMimeData*);

protected:
    void dragEnterEvent(QDragEnterEvent*) override;
    void dropEvent(QDropEvent*) override;

private:
    void refresh();
    QListWidget* m_list;
    QComboBox* m_format;
    QLineEdit* m_dir;
    QLabel* m_count;
    QPushButton* m_start;
};

class RelinkDialog : public QDialog {
    Q_OBJECT
public:
    RelinkDialog(DocumentModel*, QWidget* parent = nullptr);

private:
    void refresh();
    DocumentModel* m_model;
    QListWidget* m_list;
};

}  // namespace ni
