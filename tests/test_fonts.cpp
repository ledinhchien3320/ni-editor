#include <QtTest>
#include <QGuiApplication>
#include <QFontDatabase>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QDirIterator>
#include "font_library.h"

using namespace ni;

class TestFonts : public QObject {
    Q_OBJECT
    FontLibrary lib;
private slots:
    void initTestCase() {
        QCoreApplication::setOrganizationName("Namitaly");
        QCoreApplication::setApplicationName("NI Editor Test");
        QStandardPaths::setTestModeEnabled(true);
        QSettings().clear();
        QString err;
        QVERIFY2(lib.loadBundled(QString(NI_ASSETS_DIR) + "/fonts", &err), qPrintable(err));
    }
    void test_bundledAllVietnamese() {
        const auto fonts = lib.fonts();
        QVERIFY(fonts.size() >= 50);
        for (const auto& f : fonts)
            if (f.category != FontCategory::Cjk) QVERIFY2(FontLibrary::supportsVietnamese(f.family), qPrintable(f.family));
    }
    void test_familyNamesAreEnglishOnly() {
        // Windows registers a font under its localized family name when one exists (e.g. 나눔명조), so templates that
        // ask for "Nanum Myeongjo" would silently fall back. Every bundled font must name its family in English only.
        QDirIterator it(QString(NI_ASSETS_DIR) + "/fonts", {"*.ttf", "*.otf"}, QDir::Files, QDirIterator::Subdirectories);
        int checked = 0;
        while (it.hasNext()) {
            QFile f(it.next());
            QVERIFY(f.open(QIODevice::ReadOnly));
            const QByteArray d = f.readAll();
            auto u16 = [&](qsizetype o) { return quint16((uchar(d[o]) << 8) | uchar(d[o + 1])); };
            auto u32 = [&](qsizetype o) { return (quint32(u16(o)) << 16) | u16(o + 2); };
            qsizetype nameOff = -1;
            for (int t = 0, n = u16(4); t < n; ++t)
                if (d.mid(12 + 16 * t, 4) == "name") nameOff = u32(12 + 16 * t + 8);
            QVERIFY2(nameOff > 0, qPrintable(f.fileName()));
            for (int r = 0, n = u16(nameOff + 2); r < n; ++r) {
                const qsizetype rec = nameOff + 6 + 12 * r;
                const quint16 platform = u16(rec), lang = u16(rec + 4), id = u16(rec + 6);
                if (platform == 3 && (id == 1 || id == 16) && lang != 0x0409)
                    QFAIL(qPrintable(QString("%1: localized family name, lang 0x%2").arg(f.fileName()).arg(lang, 0, 16)));
            }
            ++checked;
        }
        QVERIFY(checked >= 100);
    }
    void test_fileFamilyMatchesManifest() {
        // Templates ask for the manifest family; Windows and macOS match family names exactly (fontconfig ignores
        // spaces, so a mismatch like "NanumMyeongjo" vs "Nanum Myeongjo" only shows up off Linux).
        QFile mf(QString(NI_ASSETS_DIR) + "/fonts/manifest.json");
        QVERIFY(mf.open(QIODevice::ReadOnly));
        for (const auto& v : QJsonDocument::fromJson(mf.readAll()).array()) {
            const auto o = v.toObject();
            for (const auto& file : o["files"].toArray()) {
                QFile f(QString(NI_ASSETS_DIR) + "/fonts/" + file.toString());
                QVERIFY(f.open(QIODevice::ReadOnly));
                const QByteArray d = f.readAll();
                auto u16 = [&](qsizetype off) { return quint16((uchar(d[off]) << 8) | uchar(d[off + 1])); };
                auto u32 = [&](qsizetype off) { return (quint32(u16(off)) << 16) | u16(off + 2); };
                qsizetype nameOff = -1;
                for (int t = 0, n = u16(4); t < n; ++t)
                    if (d.mid(12 + 16 * t, 4) == "name") nameOff = u32(12 + 16 * t + 8);
                QVERIFY(nameOff > 0);
                const qsizetype strings = nameOff + u16(nameOff + 4);
                QString legacy, typographic;
                for (int r = 0, n = u16(nameOff + 2); r < n; ++r) {
                    const qsizetype rec = nameOff + 6 + 12 * r;
                    if (u16(rec) != 3 || u16(rec + 4) != 0x0409) continue;
                    const quint16 id = u16(rec + 6), len = u16(rec + 8), at = u16(rec + 10);
                    QString s;
                    for (int k = 0; k < len; k += 2) s += QChar(u16(strings + at + k));
                    if (id == 1) legacy = s;
                    if (id == 16) typographic = s;
                }
                const QString family = typographic.isEmpty() ? legacy : typographic;
                QVERIFY2(family == o["family"].toString(), qPrintable(file.toString() + ": '" + family + "' vs '" + o["family"].toString() + "'"));
            }
        }
    }
    void test_everyBundledFontHasLicense() {
        QFile f(QString(NI_ASSETS_DIR) + "/fonts/manifest.json");
        QVERIFY(f.open(QIODevice::ReadOnly));
        for (const auto& v : QJsonDocument::fromJson(f.readAll()).array()) {
            auto o = v.toObject();
            QVERIFY(QFile::exists(QString(NI_ASSETS_DIR) + "/fonts/" + o["licenseFile"].toString()));
            QVERIFY(QStringList({"OFL", "Apache-2.0"}).contains(o["license"].toString()));
        }
    }
    void test_categoriesPopulated() {
        for (auto c : {FontCategory::Script, FontCategory::Serif, FontCategory::Sans, FontCategory::Display})
            QVERIFY(lib.fonts(c).size() >= 8);
    }
    void test_importRejectsNonVietnamese() {
        QString err;
        auto r = lib.importUserFont(QString(NI_TEST_DATA) + "/non_vietnamese.ttf", &err);
        QVERIFY(!r.has_value());
        QVERIFY2(err.contains(QStringLiteral("tiếng Việt")), qPrintable(err));
    }
    void test_importUserFont() {
        QTemporaryDir tmp;
        const QString src = QString(NI_ASSETS_DIR) + "/fonts/Allura/Allura-Regular.ttf";
        const QString copy = tmp.filePath("MyStudioFont.ttf");
        QVERIFY(QFile::copy(src, copy));
        QString err;
        auto r = lib.importUserFont(copy, &err);
        QVERIFY2(r.has_value(), qPrintable(err));
        QCOMPARE(r->category, FontCategory::User);
        QVERIFY(!r->bundled);
        QVERIFY(QFile::exists(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/fonts/MyStudioFont.ttf"));
    }
    void test_recentsOrderAndLimit() {
        const auto fonts = lib.fonts();
        for (int i = 0; i < 12; ++i) lib.markUsed(fonts[i].family);
        QCOMPARE(lib.recent().size(), 10);
        QCOMPARE(lib.recent().first(), fonts[11].family);
        lib.markUsed(fonts[5].family);
        QCOMPARE(lib.recent().first(), fonts[5].family);
        QCOMPARE(lib.recent().count(fonts[5].family), 1);
    }
    void test_favorites() {
        lib.setFavorite("Allura", true);
        QVERIFY(lib.favorites().contains("Allura"));
        lib.setFavorite("Allura", false);
        QVERIFY(!lib.favorites().contains("Allura"));
    }
    void test_unknownFamilyResolvesToAvailableFont() {
        QCOMPARE(resolvedFamily(QStringLiteral("Be Vietnam Pro")), QStringLiteral("Be Vietnam Pro"));
        const QString r = resolvedFamily(QStringLiteral("No Such Font 7f3a"));
        QVERIFY(r != QStringLiteral("No Such Font 7f3a"));
        QVERIFY(QFontDatabase::hasFamily(r) || r == QGuiApplication::font().family());
    }
};
QTEST_MAIN(TestFonts)
#include "test_fonts.moc"
