#include <QtTest>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRawFont>
#include <QStandardPaths>
#include "font_library.h"
#include "template.h"
#include "text_vars.h"

using namespace ni;

// Letters that only occur in Vietnamese (Latin with Vietnamese diacritics).
static bool hasVietnamese(const QString& s) {
    static const QString vn = QStringLiteral("ăâđêôơưĂÂĐÊÔƠƯàáảãạằắẳẵặầấẩẫậèéẻẽẹềếểễệìíỉĩịòóỏõọồốổỗộờớởỡợùúủũụừứửữựỳýỷỹỵ"
                                             "ÀÁẢÃẠẰẮẲẴẶẦẤẨẪẬÈÉẺẼẸỀẾỂỄỆÌÍỈĨỊÒÓỎÕỌỒỐỔỖỘỜỚỞỠỢÙÚỦŨỤỪỨỬỮỰỲÝỶỸỴ");
    for (QChar c : s) if (vn.contains(c)) return true;
    return false;
}

class TestStyleMinimal : public QObject {
    Q_OBJECT
    TemplateLibrary lib;
    FontLibrary fonts;
    QJsonArray decoIndex;
private slots:
    void initTestCase() {
        QStandardPaths::setTestModeEnabled(true);
        QString err;
        QVERIFY(fonts.loadBundled(QString(NI_ASSETS_DIR) + "/fonts", &err));
        lib.loadDir(QString(NI_ASSETS_DIR) + "/templates", nullptr);
        QFile f(QString(NI_ASSETS_DIR) + "/decorations/index.json");
        QVERIFY(f.open(QIODevice::ReadOnly));
        decoIndex = QJsonDocument::fromJson(f.readAll()).array();
    }
    void test_allTemplatesOnWhite() {
        for (const QString kind : {"collage", "social", "album"})
            for (const Template* t : lib.query(kind)) {
                QCOMPARE(t->background.kind, Background::Color);
                QVERIFY2(t->background.color == QColor(Qt::white), qPrintable(t->id + " " + t->background.color.name()));
            }
    }
    void test_noVietnamesePhrasesInTemplates() {
        for (const QString kind : {"text", "collage", "social", "album"})
            for (const Template* t : lib.query(kind))
                for (const auto& x : t->texts) QVERIFY2(!hasVietnamese(x.text), qPrintable(t->id + ": " + x.text));
    }
    void test_noCheesyOrnaments() {
        const QStringList banned{"heart", "ring", "sparkle", "floral", "monogram", "corner"};
        for (const auto& v : decoIndex) QVERIFY2(!banned.contains(v.toObject()["group"].toString()), qPrintable(v.toObject()["id"].toString()));
        QVERIFY(decoIndex.size() >= 15);
    }
    void test_textDecorHasCjkAccents() {
        int cjk = 0;
        for (const Template* t : lib.query("text"))
            for (const auto& x : t->texts)
                for (QChar c : x.text)
                    if (c.script() == QChar::Script_Han || c.script() == QChar::Script_Hangul) { ++cjk; goto next; }
        next:;
        int templatesWithCjk = 0;
        for (const Template* t : lib.query("text")) {
            bool has = false;
            for (const auto& x : t->texts)
                for (QChar c : x.text) has |= (c.script() == QChar::Script_Han || c.script() == QChar::Script_Hangul);
            templatesWithCjk += has;
        }
        QVERIFY2(templatesWithCjk >= 60, qPrintable(QString::number(templatesWithCjk)));
        QVERIFY(lib.query("text").size() >= 180);
    }
    void test_posterAndPhotoDiaryLayouts() {
        auto tagged = [&](const QString& kind, const QString& tag) {
            int n = 0;
            for (const Template* t : lib.query(kind)) n += t->tags.contains(tag);
            return n;
        };
        QVERIFY2(tagged("text", "poster") >= 20, qPrintable(QString::number(tagged("text", "poster"))));
        QVERIFY(tagged("text", "nhật ký ảnh") >= 10);
        QVERIFY(tagged("text", "trích dẫn") >= 15);
        QVERIFY2(tagged("social", "poster") >= 12, qPrintable(QString::number(tagged("social", "poster"))));
        QVERIFY(tagged("collage", "poster") >= 8);
    }
    void test_everyTemplateGlyphRenders() {
        // Every character a template draws must exist in its font, using long Vietnamese names for the variables.
        const CoupleInfo c{QStringLiteral("Nguyễn Thị Ngọc Ánh"), QStringLiteral("Trần Đức Huy"), QStringLiteral("12.12.2026"), QStringLiteral("Glow House")};
        for (const QString kind : {"text", "collage", "social", "album"})
            for (const Template* t : lib.query(kind))
                for (const auto& x : t->texts) {
                    QFont f(x.style.family);
                    f.setPixelSize(20);
                    const QRawFont raw = QRawFont::fromFont(f);
                    QString s = resolveVars(x.text, c);
                    if (x.style.uppercase) s = s.toUpper();
                    for (QChar ch : s) {
                        if (ch.isSpace() || ch == '\n') continue;
                        QVERIFY2(raw.supportsCharacter(ch), qPrintable(QString("%1 %2 '%3' U+%4").arg(t->id, x.style.family, QString(ch)).arg(ch.unicode(), 4, 16, QChar('0'))));
                    }
                }
    }
    void test_cjkFontsBundled() {
        QVERIFY(fonts.fonts(FontCategory::Cjk).size() >= 2);
    }
};
QTEST_MAIN(TestStyleMinimal)
#include "test_style_minimal.moc"
