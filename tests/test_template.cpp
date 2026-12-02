#include <QtTest>
#include <QJsonArray>
#include <QPainter>
#include <QJsonDocument>
#include <QStandardPaths>
#include <QTemporaryDir>
#include "face_detector.h"
#include "image_source.h"
#include "template.h"

using namespace ni;

static QJsonObject readJson(const QString& p) {
    QFile f(p);
    f.open(QIODevice::ReadOnly);
    return QJsonDocument::fromJson(f.readAll()).object();
}

class TestTemplate : public QObject {
    Q_OBJECT
    QTemporaryDir tmp;
    QString portrait, landscape, faceImg;
    const QString dir = QString(NI_TEST_DATA) + "/templates";

    DocSettings squareSettings() {
        DocSettings s;
        s.kind = DocKind::Collage;
        s.pageSizeMm = QSizeF(200, 200);
        return s;
    }
private slots:
    void initTestCase() {
        QCoreApplication::setOrganizationName("Namitaly");
        QCoreApplication::setApplicationName("NI Editor Test");
        QStandardPaths::setTestModeEnabled(true);
        QDir(userTemplateDir()).removeRecursively();
        QImage p(400, 600, QImage::Format_RGB32);
        p.fill(Qt::red);
        portrait = tmp.filePath("portrait.png");
        p.save(portrait);
        QImage l(600, 400, QImage::Format_RGB32);
        l.fill(Qt::green);
        landscape = tmp.filePath("landscape.png");
        l.save(landscape);
        // face near the top of a tall image
        QImage f(QString(NI_TEST_DATA) + "/face_portrait.jpg");
        QImage tall(512, 1400, QImage::Format_RGB32);
        tall.fill(Qt::gray);
        QPainter pa(&tall);
        pa.drawImage(0, 0, f);
        pa.end();
        faceImg = tmp.filePath("tall_face.png");
        tall.save(faceImg);
    }
    void test_parseFixture() {
        QString err;
        auto t = parseTemplate(readJson(dir + "/collage-2-pl.json"), &err);
        QVERIFY2(t, qPrintable(err));
        QCOMPARE(t->frames.size(), 2);
        QCOMPARE(t->frames[1].orientation, QStringLiteral("landscape"));
        QCOMPARE(t->texts.size(), 1);
        QCOMPARE(t->texts[0].style.family, QStringLiteral("Allura"));
        QCOMPARE(t->decorations[0].svg, QStringLiteral("divider-03"));
    }
    void test_rejectsOutOfRangeRect() {
        auto o = readJson(dir + "/album-wide.json");
        o["slots"] = QJsonArray{QJsonObject{{"rect", QJsonArray{0, 0, 1.2, 1}}, {"orientation", "any"}}};
        QString err;
        QVERIFY(!parseTemplate(o, &err));
        QVERIFY(!err.isEmpty());
    }
    void test_applyAssignsByOrientation() {
        auto t = parseTemplate(readJson(dir + "/collage-2-pl.json"), nullptr);
        Page page;
        ImageProvider prov(tmp.filePath("c"));
        applyTemplate(page, squareSettings(), *t, {landscape, portrait}, prov, nullptr);
        QCOMPARE(page.elements.size(), 4);
        QCOMPARE(std::get<ImageElement>(page.elements[0].data).path, portrait);
        QCOMPARE(std::get<ImageElement>(page.elements[1].data).path, landscape);
        QCOMPARE(page.elements[0].rectMm, QRectF(10, 10, 80, 180));
        QCOMPARE(std::get<ImageElement>(page.elements[1].data).cornerRadiusMm, 0.02 * 80);  // fraction of the frame's short side
        auto& te = std::get<TextElement>(page.elements[3].data);
        QVERIFY(qAbs(te.style.sizePt * ptToMm(1) - 0.06 * 200) < 0.01);
        QCOMPARE(page.elements[2].kind, ElementKind::Decoration);
    }
    void test_applyFewerImages() {
        auto t = parseTemplate(readJson(dir + "/album-3.json"), nullptr);
        Page page;
        ImageProvider prov(tmp.filePath("c2"));
        DocSettings s = squareSettings();
        s.pageSizeMm = QSizeF(300, 400);
        applyTemplate(page, s, *t, {portrait}, prov, nullptr);
        int imgs = 0, empty = 0;
        for (const auto& e : page.elements)
            if (auto* ie = std::get_if<ImageElement>(&e.data)) { ++imgs; empty += ie->path.isEmpty(); }
        QCOMPARE(imgs, 3);
        QCOMPARE(empty, 2);
        QCOMPARE(page.background.kind, Background::Texture);
        QCOMPARE(page.background.textureId, QStringLiteral("paper-02"));
    }
    void test_applyUsesFocus() {
        auto t = parseTemplate(readJson(dir + "/album-wide.json"), nullptr);
        Page page;
        ImageProvider prov(tmp.filePath("c3"));
        DocSettings s = squareSettings();
        s.pageSizeMm = QSizeF(400, 300);
        applyTemplate(page, s, *t, {faceImg}, prov, &sharedFaceDetector());
        const auto& c = std::get<ImageElement>(page.elements[0].data).crop;
        QVERIFY2(c.center.y() < 0.2, qPrintable(QString::number(c.center.y())));  // face is at the very top; default focus would give 0.4
    }
    void test_queryAspect() {
        TemplateLibrary lib;
        QStringList errs;
        QCOMPARE(lib.loadDir(dir, &errs), 4);
        QVERIFY(errs.isEmpty());
        auto r = lib.query("album", {}, 0.8);
        QCOMPARE(r.size(), 2);
        QCOMPARE(r[0]->id, QStringLiteral("fx-album-3"));
        QCOMPARE(lib.query("album", 1).size(), 1);
        QVERIFY(lib.byId("fx-text-names"));
    }
    void test_placeTextDecor() {
        auto t = parseTemplate(readJson(dir + "/text-names.json"), nullptr);
        auto els = placeTextDecor(*t, QRectF(50, 100, 150, 50), 400);
        QCOMPARE(els.size(), 2);
        QCOMPARE(els[0].rectMm, QRectF(50, 100, 150, 35));
        QVERIFY(!els[0].groupId.isEmpty());
        QCOMPARE(els[0].groupId, els[1].groupId);
        QVERIFY(qAbs(std::get<TextElement>(els[0].data).style.sizePt * ptToMm(1) - 25) < 0.01);
    }
    void test_hollowOutlineScalesWithDecorBox() {
        // Outlined (hollow) letters keep their weight whatever size the decor is placed at.
        QJsonObject o{{"id", "t-hollow"}, {"kind", "text"}, {"name", "x"}, {"aspect", 2.0},
                      {"texts", QJsonArray{QJsonObject{{"rect", QJsonArray{0, 0, 1, 1}}, {"text", "LOVE"},
                                                       {"style", QJsonObject{{"family", "Montserrat"}, {"sizeRel", 0.5}, {"color", "#00FFFFFF"},
                                                                             {"outline", true}, {"outlineRel", 0.01}}}}}}};
        auto t = parseTemplate(o, nullptr);
        QVERIFY(t);
        QCOMPARE(templateToJson(*t)["texts"].toArray()[0].toObject()["style"].toObject()["outlineRel"].toDouble(), 0.01);
        auto small = placeTextDecor(*t, QRectF(0, 0, 100, 50), 400);
        auto big = placeTextDecor(*t, QRectF(0, 0, 400, 200), 400);
        QCOMPARE(std::get<TextElement>(small[0].data).style.outlineWidthMm, 0.5);
        QCOMPARE(std::get<TextElement>(big[0].data).style.outlineWidthMm, 2.0);
    }
    void test_rotatedTextJudgedByItsTurnedBox() {
        // A word turned 90° along the right edge: its unturned box pokes out of 0–1, the turned one does not.
        auto withText = [](QJsonArray rect, double rot) {
            return QJsonObject{{"id", "t-rot"}, {"kind", "text"}, {"name", "x"}, {"aspect", 1.0},
                               {"texts", QJsonArray{QJsonObject{{"rect", rect}, {"rotation", rot}, {"text", "GLOW HOUSE"},
                                                                {"style", QJsonObject{{"family", "Montserrat"}, {"sizeRel", 0.05}}}}}}};
        };
        QVERIFY(parseTemplate(withText(QJsonArray{0.5, 0.45, 0.9, 0.1}, 90), nullptr));    // turned: x 0.9–1.0, y 0.05–0.95
        QVERIFY(!parseTemplate(withText(QJsonArray{0.5, 0.45, 0.9, 0.1}, 0), nullptr));    // flat, it overflows
        QVERIFY(!parseTemplate(withText(QJsonArray{0.7, 0.45, 0.9, 0.1}, 90), nullptr));   // turned, still off the right edge
    }
    void test_interleaveByLayoutAlternatesShapes() {
        auto mk = [](const QString& id, double x, Qt::Alignment al) {
            Template t;
            t.id = id;
            t.kind = "text";
            t.aspect = 2;
            TemplateText a;
            a.rect = QRectF(x, 0, 0.5, 0.5);
            a.style.align = al;
            t.texts << a;
            return t;
        };
        const Template a1 = mk("a1", 0, Qt::AlignHCenter), a2 = mk("a2", 0, Qt::AlignHCenter), a3 = mk("a3", 0, Qt::AlignHCenter);
        const Template b1 = mk("b1", 0.5, Qt::AlignLeft), b2 = mk("b2", 0.5, Qt::AlignLeft);
        QStringList ids;
        for (const Template* t : interleaveByLayout({&a1, &a2, &a3, &b1, &b2})) ids << t->id;
        QCOMPARE(ids, (QStringList{"a1", "b1", "a2", "b2", "a3"}));
        QVERIFY(layoutSignature(a1) == layoutSignature(a2));
        QVERIFY(layoutSignature(a1) != layoutSignature(b1));
    }
    void test_saveAsTemplateRoundTrip() {
        auto t = parseTemplate(readJson(dir + "/collage-2-pl.json"), nullptr);
        Page page;
        ImageProvider prov(tmp.filePath("c4"));
        applyTemplate(page, squareSettings(), *t, {portrait, landscape}, prov, nullptr);
        page.elements[3].rectMm.translate(5, -3);
        Template mine = templateFromPage(page, squareSettings(), QStringLiteral("Mẫu của tôi"));
        QVERIFY(mine.userMade);
        QCOMPARE(mine.frames.size(), 2);
        QString err;
        QVERIFY2(saveUserTemplate(mine, &err), qPrintable(err));
        TemplateLibrary lib;
        QCOMPARE(lib.loadDir(userTemplateDir(), nullptr), 1);
        const Template* loaded = lib.byId(mine.id);
        QVERIFY(loaded && loaded->userMade);
        Page again;
        applyTemplate(again, squareSettings(), *loaded, {portrait, landscape}, prov, nullptr);
        QCOMPARE(again.elements.size(), page.elements.size());
        for (int i = 0; i < page.elements.size(); ++i) {
            const QRectF a = page.elements[i].rectMm, b = again.elements[i].rectMm;
            QVERIFY(qAbs(a.x() - b.x()) < 0.1 && qAbs(a.y() - b.y()) < 0.1 && qAbs(a.width() - b.width()) < 0.1);
        }
        QCOMPARE(std::get<TextElement>(again.elements[3].data).text, QStringLiteral("{{bride}} & {{groom}}"));
    }
};
QTEST_GUILESS_MAIN(TestTemplate)
#include "test_template.moc"
