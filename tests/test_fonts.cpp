#include <QtTest>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QTemporaryDir>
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
};
QTEST_MAIN(TestFonts)
#include "test_fonts.moc"
