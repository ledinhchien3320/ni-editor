#pragma once
#include <QHash>
#include <QSettings>
#include <QString>
#include <QStringList>
#include <QVector>
#include <optional>

namespace ni {

// Every Vietnamese letter (all tones, upper and lower case) plus đ/Đ.
extern const QString kVietnameseSample;

enum class FontCategory { Script, Serif, Sans, Display, User, Cjk };  // Cjk: Chinese/Korean accent fonts (no Vietnamese)

struct FontEntry {
    QString family;
    FontCategory category = FontCategory::Sans;
    bool bundled = true;
};

class FontLibrary {
public:
    bool loadBundled(const QString& fontsDir, QString* error);
    std::optional<FontEntry> importUserFont(const QString& ttfPath, QString* error);
    void loadUserFonts();  // re-registers fonts previously imported into AppDataLocation/fonts
    QVector<FontEntry> fonts(std::optional<FontCategory> filter = {}) const;
    bool contains(const QString& family) const;
    static bool supportsVietnamese(const QString& family);

    void setFavorite(const QString& family, bool favorite);
    QStringList favorites() const;
    void markUsed(const QString& family);
    QStringList recent() const;

private:
    std::optional<FontEntry> registerFile(const QString& path, FontCategory cat, bool bundled, QString* error);
    QVector<FontEntry> m_fonts;
};

QString categoryLabel(FontCategory);
// `family` if it is installed or bundled, else a family that is: never hand the platform an unknown name
// (on macOS that starts a blocking downloadable-font lookup as soon as a glyph needs a fallback).
QString resolvedFamily(const QString& family);

}  // namespace ni
