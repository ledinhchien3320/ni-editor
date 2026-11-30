#include <QtTest>
#include <QDirIterator>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include "template.h"

using namespace ni;

static QSet<QString> idsFromIndex(const QString& path, const QString& key) {
    QFile f(path);
    f.open(QIODevice::ReadOnly);
    QSet<QString> out;
    for (const auto& v : QJsonDocument::fromJson(f.readAll()).array()) out.insert(v.toObject()[key].toString());
    return out;
}

static double overlapArea(const QRectF& a, const QRectF& b) {
    const QRectF i = a.intersected(b);
    return i.isEmpty() ? 0 : i.width() * i.height();
}

class TestTemplateLibrary : public QObject {
    Q_OBJECT
    TemplateLibrary lib;
    QStringList errors;
private slots:
    void initTestCase() { lib.loadDir(QString(NI_ASSETS_DIR) + "/templates", &errors); }
    void test_minimumCounts() {
        QVERIFY(lib.query("text").size() >= 120);
        QVERIFY(lib.query("collage").size() >= 100);
        QVERIFY(lib.query("social").size() >= 60);
        QVERIFY2(lib.query("album").size() >= 80, qPrintable(QString::number(lib.query("album").size())));
    }
    void test_allParseAndUnique() {
        QVERIFY2(errors.isEmpty(), qPrintable(errors.join('\n')));
        QSet<QString> ids;
        int files = 0;
        QDirIterator it(QString(NI_ASSETS_DIR) + "/templates", {"*.json"}, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) { it.next(); ++files; }
        QCOMPARE(lib.size(), files);  // duplicates would collapse
    }
    void test_referencesExist() {
        const auto fams = idsFromIndex(QString(NI_ASSETS_DIR) + "/fonts/manifest.json", "family");
        const auto svgs = idsFromIndex(QString(NI_ASSETS_DIR) + "/decorations/index.json", "id");
        const auto tex = idsFromIndex(QString(NI_ASSETS_DIR) + "/textures/index.json", "id");
        for (const QString kind : {"text", "collage", "social", "album"})
            for (const Template* t : lib.query(kind)) {
                for (const auto& x : t->texts) QVERIFY2(fams.contains(x.style.family), qPrintable(t->id + " " + x.style.family));
                for (const auto& d : t->decorations) QVERIFY2(svgs.contains(d.svg), qPrintable(t->id + " " + d.svg));
                if (t->background.kind == Background::Texture) QVERIFY2(tex.contains(t->background.textureId), qPrintable(t->id));
            }
    }
    void test_textInsideSafeArea() {
        for (const QString kind : {"collage", "social", "album"})
            for (const Template* t : lib.query(kind))
                for (const auto& x : t->texts) {
                    QVERIFY2(QRectF(0, 0, 1, 1).contains(x.rect), qPrintable(t->id));
                    if (kind == "album" && t->spread) {
                        const double half = 10.0 / 500.0;  // 10 mm on the narrowest spread (25×30 portrait, 500 mm wide)
                        QVERIFY2(x.rect.right() <= 0.5 - half || x.rect.left() >= 0.5 + half, qPrintable(t->id));
                    }
                }
    }
    void test_collageCoverage() {
        for (const QString kind : {"collage", "social", "album"})
            for (const Template* t : lib.query(kind)) {
                if (t->tags.contains("polaroid")) continue;
                for (int i = 0; i < t->frames.size(); ++i)
                    for (int j = i + 1; j < t->frames.size(); ++j)
                        QVERIFY2(overlapArea(t->frames[i].rect, t->frames[j].rect) <= 0.01, qPrintable(t->id));
            }
    }
    void test_albumBothSizes() {
        for (double a : {250.0 / 300, 300.0 / 250, 300.0 / 400, 400.0 / 300}) {
            bool single = false, spread = false;
            for (const Template* t : lib.query("album")) {
                if (!t->spread && qAbs(t->aspect - a) <= 0.02) single = true;
                if (t->spread && qAbs(t->aspect - 2 * a) <= 0.02) spread = true;
            }
            QVERIFY2(single && spread, qPrintable(QString::number(a)));
        }
    }
    void test_albumHasIntroAndPanorama() {
        int intro = 0, pano = 0;
        for (const Template* t : lib.query("album")) {
            intro += t->tags.contains("intro");
            pano += t->tags.contains("panorama");
        }
        QVERIFY(intro >= 4 && pano >= 4);
    }
};
QTEST_GUILESS_MAIN(TestTemplateLibrary)
#include "test_template_library.moc"
