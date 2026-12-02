#include "photo_tray.h"
#include <QRegularExpression>
#include <QDir>
#include <QFileInfo>
#include <QImageReader>
#include <QPointer>
#include <QSet>
#include "document_model.h"

namespace ni {

TrayPaths trayPaths(const QString& photo) {
    const QFileInfo fi(photo);
    TrayPaths p;
    p.folder = fi.absolutePath() + "/" + kDecorFolderName;
    p.exportFile = p.folder + "/" + fi.completeBaseName() + "_decor.jpg";
    p.designFile = p.folder + "/" + fi.completeBaseName() + "_decor.nidesign";
    return p;
}

bool isPhotoFile(const QString& path) {
    static const QSet<QString> ext{"jpg", "jpeg", "png", "tif", "tiff", "webp", "bmp"};
    return ext.contains(QFileInfo(path).suffix().toLower());
}

// "IMG_2" before "IMG_10" on every platform (QCollator's numeric mode depends on ICU being present).
static bool naturalLess(const QString& a, const QString& b) {
    int i = 0, j = 0;
    while (i < a.size() && j < b.size()) {
        if (a[i].isDigit() && b[j].isDigit()) {
            int i2 = i, j2 = j;
            while (i2 < a.size() && a[i2].isDigit()) ++i2;
            while (j2 < b.size() && b[j2].isDigit()) ++j2;
            const QString na = a.mid(i, i2 - i).remove(QRegularExpression("^0+")), nb = b.mid(j, j2 - j).remove(QRegularExpression("^0+"));
            if (na.size() != nb.size()) return na.size() < nb.size();
            if (na != nb) return na < nb;
            i = i2;
            j = j2;
        } else {
            const int c = QString::compare(QString(a[i]), QString(b[j]), Qt::CaseInsensitive);
            if (c != 0) return c < 0;
            ++i;
            ++j;
        }
    }
    return a.size() - i < b.size() - j;
}

QStringList collectPhotos(const QStringList& paths) {
    QStringList out;
    QSet<QString> seen;
    auto add = [&](const QString& f) {
        const QString abs = QFileInfo(f).absoluteFilePath();
        if (!isPhotoFile(abs) || seen.contains(abs)) return;
        if (QFileInfo(abs).absoluteDir().dirName() == kDecorFolderName) return;
        seen.insert(abs);
        out << abs;
    };
    for (const QString& p : paths) {
        const QFileInfo fi(p);
        if (fi.isDir()) {
            if (fi.fileName() == kDecorFolderName) continue;
            QStringList files = QDir(fi.absoluteFilePath()).entryList(QDir::Files, QDir::NoSort);
            std::sort(files.begin(), files.end(), naturalLess);
            for (const QString& f : files) add(fi.absoluteFilePath() + "/" + f);
        } else {
            add(p);
        }
    }
    return out;
}

TrayStatus trayStatus(const QString& photo) {
    const TrayPaths p = trayPaths(photo);
    const QFileInfo exp(p.exportFile), des(p.designFile);
    if (exp.exists() && (!des.exists() || exp.lastModified() >= des.lastModified().addSecs(-2))) return TrayStatus::Done;
    if (des.exists()) return TrayStatus::InProgress;
    return TrayStatus::New;
}

Document photoDecorDocument(const QString& photo) {
    Document d;
    d.settings.kind = DocKind::PhotoDecor;
    QImageReader r(photo);
    r.setAutoTransform(true);
    QSize px = r.size();
    if (r.transformation() & QImageIOHandler::TransformationRotate90) px.transpose();
    if (!px.isValid()) px = QSize(3600, 2400);
    d.settings.pageSizeMm = QSizeF(pxToMm(px.width(), d.settings.dpi), pxToMm(px.height(), d.settings.dpi));
    d.settings.safeMarginMm = 0;
    Page p;
    p.id = newId();
    Element base;
    base.id = QStringLiteral("base");
    base.kind = ElementKind::Image;
    base.rectMm = QRectF(QPointF(0, 0), d.settings.pageSizeMm);
    ImageElement ie;
    ie.path = photo;
    base.data = ie;
    p.elements << base;
    d.pages << p;
    return d;
}

Document syncDecor(const Document& source, const Document& target) {
    Document out = target;
    if (source.pages.isEmpty() || out.pages.isEmpty()) return out;
    const QSizeF s = source.settings.pageSizeMm, t = target.settings.pageSizeMm;
    const double k = std::min(t.width(), t.height()) / std::max(1e-6, std::min(s.width(), s.height()));
    Page& page = out.pages[0];
    QVector<Element> kept;
    for (const auto& e : page.elements) if (e.id == QStringLiteral("base")) kept << e;
    QHash<QString, QString> groups;
    for (const auto& e : source.pages[0].elements) {
        if (e.id == QStringLiteral("base")) continue;
        Element c = scaledElement(e, QPointF(0, 0), k);
        const QPointF rel(e.rectMm.center().x() / s.width(), e.rectMm.center().y() / s.height());
        const QPointF centre(rel.x() * t.width(), rel.y() * t.height());
        c.rectMm.moveCenter(centre);
        c.id = newId();
        if (!c.groupId.isEmpty()) {
            if (!groups.contains(c.groupId)) groups[c.groupId] = newId();
            c.groupId = groups[c.groupId];
        }
        kept << c;
    }
    page.elements = kept;
    out.logo = source.logo;
    return out;
}

ExportSettings trayExportSettings(const QString& photo) {
    ExportSettings s;
    s.format = ExportFormat::Jpeg;
    s.jpegQuality = 95;
    s.color = ColorTarget::Source;
    s.scale = 1.0;
    s.includeBleed = false;
    s.outputDir = trayPaths(photo).folder;
    s.namePattern = QFileInfo(photo).completeBaseName().replace('{', '(').replace('}', ')') + "_decor";
    s.overwrite = true;
    return s;
}

ExportQueue::ExportQueue(ImageProvider* prov, const FontLibrary* fonts, QObject* parent)
    : QObject(parent), m_prov(prov), m_fonts(fonts) {
    m_pool.setMaxThreadCount(1);  // one full-resolution render at a time keeps memory predictable
}

ExportQueue::~ExportQueue() { m_pool.waitForDone(); }

void ExportQueue::waitForDone() { m_pool.waitForDone(); }

QString quickPresetSuffix(QuickPreset p) {
    switch (p) {
        case QuickPreset::Print: return "print";
        case QuickPreset::Facebook: return "facebook";
        case QuickPreset::Instagram: return "instagram";
        case QuickPreset::Story: return "story";
        case QuickPreset::Original: return "original";
    }
    return {};
}

ExportSettings quickExportSettings(QuickPreset p, const Document& d, const QString& outputDir) {
    ExportSettings s;
    s.format = ExportFormat::Jpeg;
    s.outputDir = outputDir;
    s.overwrite = false;
    s.namePattern = (d.pages.size() > 1 ? QStringLiteral("{name}_{page:02}_") : QStringLiteral("{name}_")) + quickPresetSuffix(p);
    const double wMm = d.settings.pageSizeMm.width() * (d.settings.spread ? 2 : 1);
    const double longPx = std::max(wMm, d.settings.pageSizeMm.height()) / 25.4 * d.settings.dpi;
    auto fit = [&](double target) { return longPx > target ? target / longPx : 1.0; };
    switch (p) {
        case QuickPreset::Print:
            s.jpegQuality = 100;
            s.color = ColorTarget::AdobeRgb;
            s.includeBleed = d.settings.bleedMm > 0;
            break;
        case QuickPreset::Facebook: s.color = ColorTarget::SRgb; s.includeBleed = false; s.jpegQuality = 92; s.scale = fit(2048); break;
        case QuickPreset::Instagram: s.color = ColorTarget::SRgb; s.includeBleed = false; s.jpegQuality = 92; s.scale = fit(1350); break;
        case QuickPreset::Story: s.color = ColorTarget::SRgb; s.includeBleed = false; s.jpegQuality = 92; s.scale = fit(1920); break;
        case QuickPreset::Original: s.color = ColorTarget::Source; s.includeBleed = false; s.jpegQuality = 95; break;
    }
    return s;
}

void ExportQueue::enqueue(const QString& photo, const Document& doc) { enqueue(photo, doc, trayExportSettings(photo)); }

void ExportQueue::enqueue(const QString& photo, const Document& doc, const ExportSettings& s) {
    ++m_pending;
    emit pendingChanged(m_pending);
    QPointer<ExportQueue> self(this);
    ImageProvider* prov = m_prov;
    const FontLibrary* fonts = m_fonts;
    m_pool.start([self, prov, fonts, photo, doc, s] {
        QDir().mkpath(s.outputDir);
        const ExportResult r = exportDocument(doc, s, *prov, *fonts, {});
        if (!self) return;
        QMetaObject::invokeMethod(self.data(), [self, photo, r] {
            if (!self) return;
            --self->m_pending;
            emit self->pendingChanged(self->m_pending);
            emit self->finished(photo, r.ok, r.error);
        }, Qt::QueuedConnection);
    });
}

}  // namespace ni
