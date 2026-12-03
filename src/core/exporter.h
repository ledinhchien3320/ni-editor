#pragma once
#include <optional>
#include <QVector>
#include <QList>
#include <QString>
#include <QStringList>
#include <functional>
#include "document.h"
#include "font_library.h"
#include "image_source.h"

namespace ni {

enum class ExportFormat { Jpeg, Png, Tiff8, Tiff16, Pdf };
enum class ColorTarget { Source, SRgb, AdobeRgb, CustomIcc };

struct ExportSettings {
    ExportFormat format = ExportFormat::Jpeg;
    int jpegQuality = 95;
    ColorTarget color = ColorTarget::AdobeRgb;
    QString iccPath;
    double scale = 1.0;
    bool includeBleed = true;
    QString outputDir;
    QString namePattern = QStringLiteral("{name}_{page:02}");
    QList<int> pages;  // empty = all
    bool overwrite = false;  // write exactly <outputDir>/<name>.<ext>, replacing an earlier export
};

ExportSettings defaultExportSettings(DocKind);

struct ExportResult {
    bool ok = false;
    QStringList files;
    QString error;
    QStringList missingImages;
};

using ExportProgress = std::function<bool(int done, int total)>;  // return false to cancel

ExportResult exportDocument(const Document&, const ExportSettings&, ImageProvider&, const FontLibrary&, ExportProgress progress);
// "Xuất nhiều thiết kế": each .nidesign file is opened and exported with its own kind's defaults into outDir
// ({name}_{page:02}); `format` overrides the file type for all of them. Progress counts pages over every design.
struct DesignExport {
    QString design;
    bool ok = false;
    QStringList files;
    QString error;
};
QVector<DesignExport> exportDesigns(const QStringList& designs, const QString& outDir, std::optional<ExportFormat> format,
                                    ImageProvider&, const FontLibrary&, ExportProgress progress);
QString expandName(const QString& pattern, const Document&, int pageIndex);
QString uniquePath(const QString& dir, const QString& base, const QString& ext);
QColorSpace resolveColorTarget(const ExportSettings&, const Document&, int pageIndex, ImageProvider&);

}  // namespace ni
