#pragma once
#include <QObject>
#include <QStringList>
#include <QThreadPool>
#include <atomic>
#include "document.h"
#include "exporter.h"
#include "font_library.h"
#include "image_source.h"

namespace ni {

// Photo tray workflow: decorate one photo, "save & next", and every result lands next to the originals in
// <photo dir>/Namitaly Decor/<name>_decor.jpg (plus <name>_decor.nidesign so the decor can be reopened).
inline const QString kDecorFolderName = QStringLiteral("Namitaly Decor");

struct TrayPaths {
    QString folder, exportFile, designFile;
};
TrayPaths trayPaths(const QString& photoPath);

bool isPhotoFile(const QString& path);
// Files and folders (top level) dropped by the user → photo paths in natural order, without duplicates or our outputs.
QStringList collectPhotos(const QStringList& paths);

enum class TrayStatus { New, InProgress, Done };
TrayStatus trayStatus(const QString& photoPath);

// A photo-decor document whose single page is the photo, full bleed, at 300 dpi.
Document photoDecorDocument(const QString& photoPath);
// Target keeps its photo; its decor (text, ornaments, other images, logo) is replaced by the source's,
// placed at the same relative position and scaled by the ratio of the pages' short edges.
Document syncDecor(const Document& source, const Document& target);

ExportSettings trayExportSettings(const QString& photoPath);

// Exports run one at a time on a worker thread so the user can move on to the next photo immediately.
// One-click export targets. Social presets resize to the platform's long edge (never upscale) in sRGB.
enum class QuickPreset { Print, Facebook, Instagram, Story, Original };
ExportSettings quickExportSettings(QuickPreset, const Document&, const QString& outputDir);
QString quickPresetSuffix(QuickPreset);

class ExportQueue : public QObject {
    Q_OBJECT
public:
    ExportQueue(ImageProvider*, const FontLibrary*, QObject* parent = nullptr);
    ~ExportQueue() override;
    void enqueue(const QString& photoPath, const Document&);  // tray export: <photo dir>/Namitaly Decor/<name>_decor.jpg
    void enqueue(const QString& key, const Document&, const ExportSettings&);  // finished() reports `key`
    int pending() const { return m_pending; }
    void waitForDone();

signals:
    void finished(const QString& photoPath, bool ok, const QString& error);
    void pendingChanged(int);

private:
    ImageProvider* m_prov;
    const FontLibrary* m_fonts;
    QThreadPool m_pool;
    std::atomic<int> m_pending{0};
};

}  // namespace ni
