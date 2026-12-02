#include <QtTest>
#include <QRegularExpression>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRawFont>
#include <QSet>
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
        QVERIFY(lib.query("text").size() >= 150);
    }
    void test_posterAndPhotoDiaryLayouts() {
        auto tagged = [&](const QString& kind, const QString& tag) {
            int n = 0;
            for (const Template* t : lib.query(kind)) n += t->tags.contains(tag);
            return n;
        };
        QVERIFY2(tagged("text", "poster") >= 15, qPrintable(QString::number(tagged("text", "poster"))));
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
                        QVERIFY2(raw.supportsCharacter(ch), qPrintable(QString("%1 %2 '%3' U+%4").arg(t->id, x.style.family, QString(ch)).arg(uint(ch.unicode()), 4, 16, QChar('0'))));
                    }
                }
    }
    void test_brandSignatureSmallAndWidespread() {
        // Studio branding is built into templates as {{studio}} / {{set}}, always small next to the main text.
        auto isBrand = [](const TemplateText& x) { return x.text.contains("{{studio}}") || x.text.contains("{{set}}"); };
        QMap<QString, int> branded;
        for (const QString kind : {"text", "collage", "social", "album"})
            for (const Template* t : lib.query(kind)) {
                double biggest = 0;
                for (const auto& x : t->texts) if (!isBrand(x)) biggest = std::max(biggest, x.sizeRel);
                bool has = false;
                for (const auto& x : t->texts) {
                    if (!isBrand(x)) continue;
                    has = true;
                    const double limit = kind == "text" ? 0.12 : 0.02;  // text decor sizes are relative to a short box
                    QVERIFY2(x.sizeRel <= limit, qPrintable(t->id + " brand too big " + QString::number(x.sizeRel)));
                    if (biggest > 0) QVERIFY2(x.sizeRel <= biggest * 0.5, qPrintable(t->id + " brand not subordinate"));
                }
                branded[kind] += has;
            }
        QVERIFY2(branded["collage"] >= 40, qPrintable(QString::number(branded["collage"])));
        QVERIFY2(branded["social"] >= 40, qPrintable(QString::number(branded["social"])));
        QVERIFY2(branded["album"] >= 8, qPrintable(QString::number(branded["album"])));
    }
    void test_refinedMinimalLayouts() {
        auto tagged = [&](const QString& kind, const QString& tag) {
            int n = 0;
            for (const Template* t : lib.query(kind)) n += t->tags.contains(tag);
            return n;
        };
        QVERIFY2(tagged("collage", "tối giản") >= 20, qPrintable(QString::number(tagged("collage", "tối giản"))));
        QVERIFY2(tagged("social", "tối giản") >= 15, qPrintable(QString::number(tagged("social", "tối giản"))));
        // minimal photo layouts keep generous white space: photos cover at most 70% of the page
        for (const QString kind : {"collage", "social"})
            for (const Template* t : lib.query(kind)) {
                if (!t->tags.contains("tối giản")) continue;
                double area = 0;
                for (const auto& f : t->frames) area += f.rect.width() * f.rect.height();
                QVERIFY2(area <= 0.7, qPrintable(t->id + " " + QString::number(area)));
            }
    }
    void test_reportageSet() {
        // Wedding-day reportage (phóng sự cưới): timeline stamps, chapters, sequences, viewfinder marks.
        auto tagged = [&](const QString& kind) {
            QVector<const Template*> out;
            for (const Template* t : lib.query(kind)) if (t->tags.contains("phóng sự")) out << t;
            return out;
        };
        QVERIFY2(tagged("text").size() >= 40, qPrintable(QString::number(tagged("text").size())));
        QVERIFY2(tagged("collage").size() >= 15, qPrintable(QString::number(tagged("collage").size())));
        QVERIFY2(tagged("social").size() >= 12, qPrintable(QString::number(tagged("social").size())));
        QVERIFY2(tagged("album").size() >= 8, qPrintable(QString::number(tagged("album").size())));
        static const QRegularExpression hhmm("\\b\\d{2}[:.]\\d{2}\\b");
        auto stamped = [&](const QString& kind) {
            int n = 0;
            for (const Template* t : tagged(kind)) {
                bool has = false;
                for (const auto& x : t->texts) has = has || hhmm.match(x.text).hasMatch();
                n += has;
            }
            return n;
        };
        QVERIFY2(stamped("text") >= 15, qPrintable(QString::number(stamped("text"))));
        QVERIFY2(stamped("collage") + stamped("social") >= 15, qPrintable(QString::number(stamped("collage") + stamped("social"))));
        QStringList reportageOrnaments;
        for (const auto& v : decoIndex)
            if (v.toObject()["group"].toString() == "reportage") reportageOrnaments << v.toObject()["id"].toString();
        QVERIFY2(reportageOrnaments.size() >= 5, qPrintable(reportageOrnaments.join(',')));
        int usingOrnament = 0;
        for (const QString kind : {"text", "collage", "social", "album"})
            for (const Template* t : tagged(kind)) {
                bool uses = false;
                for (const auto& d : t->decorations) uses = uses || reportageOrnaments.contains(d.svg);
                usingOrnament += uses;
            }
        QVERIFY2(usingOrnament >= 20, qPrintable(QString::number(usingOrnament)));
    }
    void test_textDecorRebuiltForPhotoDecor() {
        // Text decor for photos: no couple names or dates, studio = NAMITALY, big brand text = GLOW HOUSE,
        // every line its own part, each template filed under one style.
        static const QStringList styles{"Hàn Quốc", "Trung Quốc", "Việt Nam", "Tạp chí", "Viết tay", "Tối giản", "Phóng sự", "Nghi lễ"};
        QMap<QString, int> perStyle;
        int namitaly = 0, glowBiggest = 0;
        for (const Template* t : lib.query("text")) {
            QStringList own;
            for (const QString& st : styles) if (t->tags.contains(st)) own << st;
            QVERIFY2(own.size() == 1, qPrintable(t->id + " styles: " + own.join(',')));
            perStyle[own.first()]++;
            QVERIFY2(t->texts.size() >= 2, qPrintable(t->id + " needs separate parts"));
            bool hasNamitaly = false;
            const TemplateText* biggest = nullptr;
            for (const auto& x : t->texts) {
                QVERIFY2(!x.text.contains("{{"), qPrintable(t->id + ": " + x.text));
                if (x.text.contains('\n')) {
                    const QString stacked = QString(x.text).remove('\n');  // own the string: the loop must not run over a dead temporary
                    for (QChar c : stacked) {  // only vertical CJK may stack characters
                        const ushort u = c.unicode();
                        const bool cjk = (u >= 0x3400 && u <= 0x9FFF) || (u >= 0xF900 && u <= 0xFAFF) || (u >= 0xAC00 && u <= 0xD7AF) || (u >= 0x1100 && u <= 0x11FF) || (u >= 0x3130 && u <= 0x318F);
                        QVERIFY2(cjk || c.isSpace(), qPrintable(t->id + QStringLiteral(" U+%1 in ").arg(u, 4, 16, QChar('0')) + x.text.toUtf8().toHex(' ')));
                    }
                }
                hasNamitaly |= x.text.contains("namitaly", Qt::CaseInsensitive);
                if (!biggest || x.sizeRel > biggest->sizeRel) biggest = &x;
            }
            namitaly += hasNamitaly;
            glowBiggest += biggest && biggest->text.compare("GLOW HOUSE", Qt::CaseInsensitive) == 0;
        }
        for (const QString& st : styles) QVERIFY2(perStyle[st] >= 12, qPrintable(st + " " + QString::number(perStyle[st])));
        QVERIFY2(namitaly >= 40, qPrintable(QString::number(namitaly)));
        QVERIFY2(glowBiggest >= 30, qPrintable(QString::number(glowBiggest)));
    }
    void test_ceremonyTypoInEnglish() {
        // Typo per ceremony of a Vietnamese wedding day, worded in English (studio rule), CJK accents where fitting.
        int n = 0, xi = 0;
        QSet<QString> ceremonies;
        const QStringList wanted{"TEA CEREMONY", "ENGAGEMENT", "WELCOMING THE BRIDE", "RECEPTION", "WEDDING CEREMONY", "FAMILY BLESSING"};
        for (const Template* t : lib.query("text")) {
            if (!t->tags.contains("Nghi lễ")) continue;
            ++n;
            for (const auto& x : t->texts) {
                xi += x.text.contains(QChar(0x56CD));  // 囍
                for (const QString& w : wanted) if (x.text.toUpper().contains(w)) ceremonies << w;
            }
        }
        QVERIFY2(n >= 30, qPrintable(QString::number(n)));
        QVERIFY2(xi >= 8 && xi <= n / 2, qPrintable(QString::number(xi)));  // an accent, not on everything
        QCOMPARE(ceremonies.size(), wanted.size());
    }
    void test_moreReportageText() {
        int n = 0;
        for (const Template* t : lib.query("text")) n += t->tags.contains("Phóng sự");
        QVERIFY2(n >= 85, qPrintable(QString::number(n)));  // 61 before the Dec 2026 fanpage update
    }
    void test_studioLayoutsLikeVietnameseFanpages() {
        auto count = [&](const QString& kind, const QString& tag, std::optional<double> aspect = {}, bool spread = false) {
            int n = 0;
            for (const Template* t : lib.query(kind, {}, aspect))
                n += t->tags.contains(tag) && (!aspect || kind != "album" || t->spread == spread);
            return n;
        };
        QVERIFY2(count("social", "truyền thông", 2.0 / 3.0) >= 20, qPrintable(QString::number(count("social", "truyền thông", 2.0 / 3.0))));
        QVERIFY(count("social", "truyền thông", 0.8) >= 10);
        int dense = 0;
        for (const Template* t : lib.query("social")) dense += t->imageCount >= 8;
        QVERIFY2(dense >= 8, qPrintable(QString::number(dense)));
        QVERIFY(count("collage", "contact sheet") >= 4);
        QVERIFY(count("collage", "instax") >= 4);
        QVERIFY(count("collage", "bento") >= 4);
        QVERIFY2(count("album", "25x35-p", 500.0 / 350.0, true) >= 30, qPrintable(QString::number(count("album", "25x35-p", 500.0 / 350.0, true))));
        int covers = 0;
        for (const Template* t : lib.query("album")) covers += t->tags.contains("bìa") && !t->spread;
        QVERIFY2(covers >= 18, qPrintable(QString::number(covers)));
    }
    void test_textLayoutsAreVaried() {
        // Not one centred stack in different fonts: many compositions, rotated and hollow letters, vertical CJK,
        // tall and wide boxes, and several compositions inside every style.
        static const QStringList styles{"Hàn Quốc", "Trung Quốc", "Việt Nam", "Tạp chí", "Viết tay", "Tối giản", "Phóng sự", "Nghi lễ"};
        QSet<QString> sigs;
        QMap<QString, QSet<QString>> perStyle;
        int rotated = 0, hollow = 0, vertical = 0, tall = 0, wide = 0, offCentre = 0;
        for (const Template* t : lib.query("text")) {
            const QString sig = layoutSignature(*t);
            sigs << sig;
            for (const QString& st : styles) if (t->tags.contains(st)) perStyle[st] << sig;
            bool r = false, h = false, v = false, oc = false;
            for (const auto& x : t->texts) {
                r |= x.rotation != 0;
                h |= x.style.outline && x.style.color.alpha() == 0;
                v |= x.text.contains('\n');
                oc |= !(x.style.align & Qt::AlignHCenter);
            }
            rotated += r; hollow += h; vertical += v; offCentre += oc;
            tall += t->aspect < 0.8;
            wide += t->aspect >= 5;
        }
        QVERIFY2(sigs.size() >= 120, qPrintable(QString::number(sigs.size())));
        for (const QString& st : styles) QVERIFY2(perStyle[st].size() >= 12, qPrintable(st + " " + QString::number(perStyle[st].size())));
        QVERIFY2(rotated >= 12, qPrintable(QString::number(rotated)));
        QVERIFY2(hollow >= 10, qPrintable(QString::number(hollow)));
        QVERIFY2(vertical >= 14, qPrintable(QString::number(vertical)));
        QVERIFY2(tall >= 14, qPrintable(QString::number(tall)));
        QVERIFY2(wide >= 8, qPrintable(QString::number(wide)));
        QVERIFY2(offCentre >= 80, qPrintable(QString::number(offCentre)));
    }
    void test_cjkFontsBundled() {
        QVERIFY(fonts.fonts(FontCategory::Cjk).size() >= 2);
    }
};
QTEST_MAIN(TestStyleMinimal)
#include "test_style_minimal.moc"
