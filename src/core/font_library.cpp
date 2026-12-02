#include "font_library.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRawFont>
#include <QStandardPaths>
#ifdef Q_OS_MACOS
#include <CoreText/CoreText.h>
#endif

namespace ni {

const QString kVietnameseSample = QStringLiteral(
    "AEIOUYaeiouyÀÁÂÃÈÉÊÌÍÒÓÔÕÙÚÝàáâãèéêìíòóôõùúýĂăĐđĨĩŨũƠơƯưẠạẢảẤấẦầẨẩẪẫẬậẮắẰằẲẳẴẵẶặẸẹẺẻẼẽẾếỀềỂểỄễỆệỈỉỊịỌọỎỏỐốỒồỔổỖỗỘộỚớỜờỞởỠỡỢợỤụỦủỨứỪừỬửỮữỰựỲỳỴỵỶỷỸỹ");

namespace {
FontCategory categoryFromString(const QString& s) {
    if (s == "script") return FontCategory::Script;
    if (s == "serif") return FontCategory::Serif;
    if (s == "display") return FontCategory::Display;
    if (s == "cjk") return FontCategory::Cjk;
    return FontCategory::Sans;
}
QString userFontDir() { return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/fonts"; }
bool rawCovers(const QRawFont& raw) {
    if (!raw.isValid()) return false;
    for (QChar c : kVietnameseSample)
        if (!raw.supportsCharacter(c)) return false;
    return true;
}
}  // namespace

QString categoryLabel(FontCategory c) {
    switch (c) {
        case FontCategory::Script: return QStringLiteral("Viết tay");
        case FontCategory::Serif: return QStringLiteral("Có chân");
        case FontCategory::Sans: return QStringLiteral("Hiện đại");
        case FontCategory::Display: return QStringLiteral("Trang trí");
        case FontCategory::User: return QStringLiteral("Của tôi");
        case FontCategory::Cjk: return QStringLiteral("Hàn/Trung");
    }
    return {};
}

QString resolvedFamily(const QString& family) {
    if (!family.isEmpty() && QFontDatabase::hasFamily(family)) return family;
    if (QFontDatabase::hasFamily(QStringLiteral("Be Vietnam Pro"))) return QStringLiteral("Be Vietnam Pro");
    return QGuiApplication::font().family();
}

#ifdef Q_OS_MACOS
// Qt keeps application fonts private to its own database; Core Text must know them too, or looking up glyph
// fallbacks for their family name turns into a download request.
static void registerWithCoreText(const QString& path) {
    const QByteArray p = QFile::encodeName(path);
    CFURLRef url = CFURLCreateFromFileSystemRepresentation(nullptr, reinterpret_cast<const UInt8*>(p.constData()), p.size(), false);
    if (!url) return;
    CTFontManagerRegisterFontsForURL(url, kCTFontManagerScopeProcess, nullptr);  // "already registered" is fine
    CFRelease(url);
}
#endif

std::optional<FontEntry> FontLibrary::registerFile(const QString& path, FontCategory cat, bool bundled, QString* error) {
#ifdef Q_OS_MACOS
    registerWithCoreText(path);
#endif
    const int id = QFontDatabase::addApplicationFont(path);
    if (id < 0) {
        if (error) *error = QStringLiteral("Không đọc được font: %1").arg(QFileInfo(path).fileName());
        return std::nullopt;
    }
    const QStringList fams = QFontDatabase::applicationFontFamilies(id);
    if (fams.isEmpty()) return std::nullopt;
    FontEntry e{fams.first(), cat, bundled};
    if (!contains(e.family)) m_fonts.append(e);
    return e;
}

bool FontLibrary::loadBundled(const QString& fontsDir, QString* error) {
    QFile f(fontsDir + "/manifest.json");
    if (!f.open(QIODevice::ReadOnly)) {
        if (error) *error = QStringLiteral("Không tìm thấy bộ font: %1").arg(f.fileName());
        return false;
    }
    const auto arr = QJsonDocument::fromJson(f.readAll()).array();
    for (const auto& v : arr) {
        const auto o = v.toObject();
        const auto cat = categoryFromString(o["category"].toString());
        for (const auto& file : o["files"].toArray()) registerFile(fontsDir + "/" + file.toString(), cat, true, nullptr);
    }
    return !m_fonts.isEmpty();
}

std::optional<FontEntry> FontLibrary::importUserFont(const QString& ttfPath, QString* error) {
    QRawFont raw(ttfPath, 12);
    if (!raw.isValid()) {
        if (error) *error = QStringLiteral("Tệp không phải font hợp lệ.");
        return std::nullopt;
    }
    if (!rawCovers(raw)) {
        if (error) *error = QStringLiteral("Font này thiếu dấu tiếng Việt nên không thể dùng.");
        return std::nullopt;
    }
    QDir().mkpath(userFontDir());
    const QString dest = userFontDir() + "/" + QFileInfo(ttfPath).fileName();
    if (QFileInfo(dest).absoluteFilePath() != QFileInfo(ttfPath).absoluteFilePath()) {
        QFile::remove(dest);
        if (!QFile::copy(ttfPath, dest)) {
            if (error) *error = QStringLiteral("Không sao chép được font.");
            return std::nullopt;
        }
    }
    const int id = QFontDatabase::addApplicationFont(dest);
    const QStringList fams = id >= 0 ? QFontDatabase::applicationFontFamilies(id) : QStringList();
    if (fams.isEmpty()) {
        if (error) *error = QStringLiteral("Không đọc được font.");
        return std::nullopt;
    }
    FontEntry e{fams.first(), FontCategory::User, false};
    for (auto& existing : m_fonts)
        if (existing.family == e.family) { existing = e; return e; }
    m_fonts.append(e);
    return e;
}

void FontLibrary::loadUserFonts() {
    for (const auto& fi : QDir(userFontDir()).entryInfoList({"*.ttf", "*.otf"}, QDir::Files))
        registerFile(fi.absoluteFilePath(), FontCategory::User, false, nullptr);
}

QVector<FontEntry> FontLibrary::fonts(std::optional<FontCategory> filter) const {
    if (!filter) return m_fonts;
    QVector<FontEntry> out;
    for (const auto& f : m_fonts)
        if (f.category == *filter) out.append(f);
    return out;
}

bool FontLibrary::contains(const QString& family) const {
    for (const auto& f : m_fonts)
        if (f.family == family) return true;
    return false;
}

bool FontLibrary::supportsVietnamese(const QString& family) {
    QFont font(family);
    font.setPixelSize(12);
    return rawCovers(QRawFont::fromFont(font));
}

void FontLibrary::setFavorite(const QString& family, bool fav) {
    QSettings s;
    QStringList l = s.value("fonts/favorites").toStringList();
    l.removeAll(family);
    if (fav) l.append(family);
    s.setValue("fonts/favorites", l);
}

QStringList FontLibrary::favorites() const { return QSettings().value("fonts/favorites").toStringList(); }

void FontLibrary::markUsed(const QString& family) {
    QSettings s;
    QStringList l = s.value("fonts/recent").toStringList();
    l.removeAll(family);
    l.prepend(family);
    while (l.size() > 10) l.removeLast();
    s.setValue("fonts/recent", l);
}

QStringList FontLibrary::recent() const { return QSettings().value("fonts/recent").toStringList(); }

}  // namespace ni
