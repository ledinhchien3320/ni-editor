#include "exporter.h"
#include "document_json.h"
#include <QDate>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QImageWriter>
#include <QPageSize>
#include <QPdfWriter>
#include <QRegularExpression>
#include "renderer.h"
#include "tiff_writer.h"

namespace ni {

namespace {
QString sanitize(QString s) {
    static const QRegularExpression bad(QStringLiteral("[\\\\/:*?\"<>|]"));
    return s.replace(bad, "_").trimmed();
}

QStringList missingForPages(const Document& d, const QList<int>& pages) {
    QStringList out;
    auto check = [&](const QString& p) {
        if (!p.isEmpty() && !QFileInfo::exists(p) && !out.contains(p)) out << p;
    };
    if (d.logo.enabled) check(d.logo.path);
    for (int i : pages) {
        const Page& pg = d.pages[i];
        if (pg.background.kind == Background::BlurredImage) check(pg.background.imagePath);
        for (const auto& e : pg.elements)
            if (auto* im = std::get_if<ImageElement>(&e.data))
                if (!e.hidden) check(im->path);
    }
    return out;
}

QString extFor(ExportFormat f) {
    switch (f) {
        case ExportFormat::Jpeg: return "jpg";
        case ExportFormat::Png: return "png";
        case ExportFormat::Tiff8:
        case ExportFormat::Tiff16: return "tif";
        case ExportFormat::Pdf: return "pdf";
    }
    return "jpg";
}
}  // namespace

ExportSettings defaultExportSettings(DocKind k) {
    ExportSettings s;
    if (k == DocKind::Social) {
        s.color = ColorTarget::SRgb;
        s.includeBleed = false;
    }
    return s;
}

QVector<DesignExport> exportDesigns(const QStringList& designs, const QString& outDir, std::optional<ExportFormat> format,
                                    ImageProvider& prov, const FontLibrary& fonts, ExportProgress progress) {
    QVector<DesignExport> out;
    QVector<std::optional<Document>> docs;
    int total = 0;
    for (const QString& f : designs) {
        DesignExport item;
        item.design = f;
        QString err;
        auto d = loadDocument(f, &err);
        if (!d) item.error = err.isEmpty() ? QStringLiteral("Không mở được tệp thiết kế.") : err;
        else total += int(d->pages.size());
        docs << d;
        out << item;
    }
    int before = 0;
    bool cancelled = false;
    for (int i = 0; i < out.size() && !cancelled; ++i) {
        if (!docs[i]) continue;
        const Document& d = *docs[i];
        ExportSettings s = defaultExportSettings(d.settings.kind);
        if (format) s.format = *format;
        s.outputDir = outDir;
        const ExportResult r = exportDocument(d, s, prov, fonts, [&](int done, int) {
            if (progress && !progress(before + done, total)) cancelled = true;
            return !cancelled;
        });
        out[i].ok = r.ok;
        out[i].files = r.files;
        out[i].error = r.error;
        before += int(d.pages.size());
    }
    if (progress && !cancelled && total > 0) progress(total, total);
    return out;
}

QString expandName(const QString& pattern, const Document& d, int pageIndex) {
    QString name = d.filePath.isEmpty() ? QStringLiteral("thiet-ke") : QFileInfo(d.filePath).completeBaseName();
    QString out = pattern;
    out.replace("{name}", name);
    out.replace("{page:02}", QString("%1").arg(pageIndex + 1, 2, 10, QChar('0')));
    out.replace("{page:03}", QString("%1").arg(pageIndex + 1, 3, 10, QChar('0')));
    out.replace("{page}", QString::number(pageIndex + 1));
    out.replace("{date}", QDate::currentDate().toString("yyyyMMdd"));
    out.replace("{bride}", d.couple.bride);
    out.replace("{groom}", d.couple.groom);
    out = sanitize(out);
    return out.isEmpty() ? QStringLiteral("thiet-ke") : out;
}

QString uniquePath(const QString& dir, const QString& base, const QString& ext) {
    QDir d(dir);
    QString cand = d.filePath(base + "." + ext);
    for (int i = 1; QFileInfo::exists(cand); ++i) cand = d.filePath(QStringLiteral("%1_%2.%3").arg(base).arg(i).arg(ext));
    return cand;
}

QColorSpace resolveColorTarget(const ExportSettings& s, const Document& d, int pageIndex, ImageProvider& prov) {
    // Qt's PDF writer cannot embed an ICC output intent, so PDF pixels must be sRGB to be read correctly.
    if (s.format == ExportFormat::Pdf) return QColorSpace::SRgb;
    switch (s.color) {
        case ColorTarget::SRgb: return QColorSpace::SRgb;
        case ColorTarget::AdobeRgb: return QColorSpace::AdobeRgb;
        case ColorTarget::CustomIcc: {
            QFile f(s.iccPath);
            if (f.open(QIODevice::ReadOnly)) {
                QColorSpace cs = QColorSpace::fromIccProfile(f.readAll());
                if (cs.isValid()) return cs;
            }
            return QColorSpace::AdobeRgb;
        }
        case ColorTarget::Source:
            if (pageIndex >= 0 && pageIndex < d.pages.size())
                for (const auto& e : d.pages[pageIndex].elements)
                    if (auto* im = std::get_if<ImageElement>(&e.data))
                        if (!im->path.isEmpty()) {
                            QColorSpace cs = prov.info(im->path).colorSpace;
                            if (cs.isValid()) return cs;
                        }
            return QColorSpace::SRgb;
    }
    return QColorSpace::SRgb;
}

ExportResult exportDocument(const Document& d, const ExportSettings& s, ImageProvider& prov, const FontLibrary&,
                            ExportProgress progress) {
    ExportResult r;
    QList<int> pages = s.pages;
    if (pages.isEmpty())
        for (int i = 0; i < d.pages.size(); ++i) pages << i;
    pages.erase(std::remove_if(pages.begin(), pages.end(), [&](int i) { return i < 0 || i >= d.pages.size(); }), pages.end());
    if (pages.isEmpty()) {
        r.error = QStringLiteral("Không có trang nào để xuất.");
        return r;
    }
    r.missingImages = missingForPages(d, pages);
    if (!r.missingImages.isEmpty()) {
        r.error = QStringLiteral("Không tìm thấy ảnh gốc, hãy liên kết lại trước khi xuất:\n") + r.missingImages.join('\n');
        return r;
    }
    QStringList unreadable;
    for (int i : pages) {
        auto check = [&](const QString& p) {
            if (p.isEmpty() || unreadable.contains(p)) return;
            QImageReader rd(p);
            if (!rd.canRead() || !rd.size().isValid()) unreadable << p;
        };
        for (const auto& e : d.pages[i].elements)
            if (auto* im = std::get_if<ImageElement>(&e.data); im && !e.hidden) check(im->path);
        if (d.pages[i].background.kind == Background::BlurredImage) check(d.pages[i].background.imagePath);
    }
    if (d.logo.enabled && !d.logo.path.endsWith(".svg", Qt::CaseInsensitive)) {
        QImageReader rd(d.logo.path);
        if (!rd.canRead()) unreadable << d.logo.path;
    }
    auto unreadableError = [](const QStringList& files) {
        return QStringLiteral("Không đọc được ảnh gốc (tệp hỏng hoặc mất kết nối NAS), hãy kiểm tra lại trước khi xuất:\n") + files.join('\n');
    };
    if (!unreadable.isEmpty()) {
        r.missingImages = unreadable;
        r.error = unreadableError(unreadable);
        return r;
    }
    if (!QDir().mkpath(s.outputDir)) {
        r.error = QStringLiteral("Không tạo được thư mục xuất: %1").arg(s.outputDir);
        return r;
    }
    QStringList failed;
    RenderOptions o;
    o.failedImages = &failed;
    o.dpi = qRound(d.settings.dpi * s.scale);
    o.includeBleed = s.includeBleed;
    o.sixteenBit = s.format == ExportFormat::Tiff16;
    const QString ext = extFor(s.format);

    if (s.format == ExportFormat::Pdf) {
        const QString path = uniquePath(s.outputDir, expandName(s.namePattern.contains("{page") ? "{name}" : s.namePattern, d, 0), ext);
        o.target = resolveColorTarget(s, d, pages.first(), prov);
        const QSizeF c = d.canvasSizeMm();
        const double b = s.includeBleed ? d.settings.bleedMm : 0;
        QPdfWriter pdf(path);
        pdf.setCreator("NI Editor");
        pdf.setResolution(o.dpi);
        pdf.setPageSize(QPageSize(QSizeF(c.width() + 2 * b, c.height() + 2 * b), QPageSize::Millimeter));
        pdf.setPageMargins(QMarginsF(0, 0, 0, 0));
        QPainter p(&pdf);
        const double pxPerMm = o.dpi / 25.4;
        for (int n = 0; n < pages.size(); ++n) {
            if (n > 0) pdf.newPage();
            p.save();
            p.scale(pxPerMm, pxPerMm);
            p.translate(b, b);
            paintPage(p, d, pages[n], prov, o, pxPerMm);
            p.restore();
            if (!failed.isEmpty()) {
                p.end();
                QFile::remove(path);
                r.missingImages = failed;
                r.error = unreadableError(failed);
                return r;
            }
            if (progress && !progress(n + 1, pages.size())) {
                p.end();
                QFile::remove(path);
                r.error = QStringLiteral("Đã hủy xuất.");
                return r;
            }
        }
        p.end();
        r.files << path;
        r.ok = true;
        return r;
    }

    for (int n = 0; n < pages.size(); ++n) {
        const int pi = pages[n];
        o.target = resolveColorTarget(s, d, pi, prov);
        QImage img = renderPage(d, pi, prov, o);
        if (!failed.isEmpty()) {
            for (const QString& f : r.files) QFile::remove(f);
            r.files.clear();
            r.missingImages = failed;
            r.error = unreadableError(failed);
            return r;
        }
        const QString path = s.overwrite ? QDir(s.outputDir).filePath(expandName(s.namePattern, d, pi) + "." + ext)
                                         : uniquePath(s.outputDir, expandName(s.namePattern, d, pi), ext);
        QString err;
        bool ok = false;
        if (s.format == ExportFormat::Tiff8 || s.format == ExportFormat::Tiff16) {
            ok = writeTiff(img, o.target.iccProfile(), o.dpi, path, &err);
        } else {
            QImageWriter w(path, s.format == ExportFormat::Png ? "png" : "jpg");
            if (s.format == ExportFormat::Jpeg) w.setQuality(s.jpegQuality);
            ok = w.write(img);
            if (!ok) err = w.errorString();
        }
        if (!ok) {
            r.error = QStringLiteral("Lỗi khi ghi tệp %1: %2").arg(path, err);
            return r;
        }
        r.files << path;
        if (progress && !progress(n + 1, pages.size())) {
            r.error = QStringLiteral("Đã hủy xuất.");
            return r;
        }
    }
    r.ok = true;
    return r;
}

}  // namespace ni
