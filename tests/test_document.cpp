#include <QtTest>
#include <QTemporaryDir>
#include <QImage>
#include "document.h"
#include "document_json.h"

using namespace ni;

static Document sampleDoc(const QString& imgPath) {
    Document d;
    d.settings.kind = DocKind::Album;
    d.settings.pageSizeMm = QSizeF(300, 400);
    d.settings.spread = true;
    d.settings.bleedMm = 3;
    d.couple = {"Lan", "Minh", "12.12.2026", "Glow House"};
    d.logo.enabled = true;
    d.logo.path = imgPath;
    for (int p = 0; p < 2; ++p) {
        Page page;
        page.id = newId();
        page.background.kind = Background::Texture;
        page.background.textureId = "paper-02";
        Element img;
        img.id = newId();
        img.kind = ElementKind::Image;
        img.rectMm = QRectF(10, 20, 100, 150);
        img.rotationDeg = 3;
        img.groupId = "g1";
        ImageElement ie;
        ie.path = imgPath;
        ie.crop.scale = 1.7;
        ie.crop.center = QPointF(0.3, 0.6);
        ie.crop.rotationDeg = 12;
        ie.crop.flipH = true;
        ie.crop.userAdjusted = true;
        ie.cornerRadiusMm = 4;
        img.data = ie;
        Element txt;
        txt.id = newId();
        txt.kind = ElementKind::Text;
        txt.rectMm = QRectF(50, 300, 200, 40);
        txt.opacity = 0.8;
        TextElement te;
        te.text = QStringLiteral("{{bride}} & {{groom}} — Ngày chung đôi");
        te.style.family = "Great Vibes";
        te.style.sizePt = 48;
        te.style.color = QColor(58, 46, 42);
        te.style.shadow = true;
        te.style.align = Qt::AlignRight;
        txt.data = te;
        Element deco;
        deco.id = newId();
        deco.kind = ElementKind::Decoration;
        deco.rectMm = QRectF(100, 280, 100, 10);
        deco.locked = true;
        deco.hidden = true;
        deco.data = DecorationElement{"divider-03", QColor("#c9a96e")};
        page.elements = {img, txt, deco};
        d.pages.append(page);
    }
    return d;
}

static QString makeImage(const QString& path) {
    QImage im(40, 30, QImage::Format_RGB32);
    im.fill(Qt::red);
    im.save(path);
    return path;
}

class TestDocument : public QObject {
    Q_OBJECT
private slots:
    void test_roundTrip() {
        QTemporaryDir dir;
        auto img = makeImage(dir.filePath("a.jpg"));
        Document d = sampleDoc(img);
        QString err;
        QVERIFY2(saveDocument(d, dir.filePath("w.nidesign"), &err), qPrintable(err));
        auto loaded = loadDocument(dir.filePath("w.nidesign"), &err);
        QVERIFY2(loaded.has_value(), qPrintable(err));
        QCOMPARE(QJsonDocument(toJson(*loaded)).toJson(), QJsonDocument(toJson(d)).toJson());
        QCOMPARE(loaded->pages.size(), 2);
        auto& ie = std::get<ImageElement>(loaded->pages[0].elements[0].data);
        QCOMPARE(ie.crop.scale, 1.7);
        QVERIFY(ie.crop.flipH);
        QCOMPARE(std::get<TextElement>(loaded->pages[0].elements[1].data).style.align, Qt::Alignment(Qt::AlignRight));
    }
    void test_brandRoundTripAndDefaults() {
        Document d;
        d.couple.studio = QStringLiteral("Namitaly Bridal");
        d.couple.brandSet = QStringLiteral("Glow House 2");
        d.pages << Page{newId(), {}, {}};
        QString err;
        auto back = fromJson(toJson(d), &err);
        QVERIFY2(back, qPrintable(err));
        QCOMPARE(back->couple.studio, QStringLiteral("Namitaly Bridal"));
        QCOMPARE(back->couple.brandSet, QStringLiteral("Glow House 2"));
        // files saved before the brand fields existed get the studio defaults
        QJsonObject o = toJson(d);
        QJsonObject c = o["couple"].toObject();
        c.remove("studio");
        c.remove("set");
        o["couple"] = c;
        auto old = fromJson(o, &err);
        QVERIFY(old);
        QCOMPARE(old->couple.studio, QStringLiteral("NAMITALY STUDIO"));
        QCOMPARE(old->couple.brandSet, QStringLiteral("GLOW HOUSE"));
    }
    void test_spreadCanvasSize() {
        Document d;
        d.settings.pageSizeMm = QSizeF(300, 400);
        d.settings.spread = true;
        QCOMPARE(d.canvasSizeMm(), QSizeF(600, 400));
        d.settings.spread = false;
        QCOMPARE(d.canvasSizeMm(), QSizeF(300, 400));
    }
    void test_relativePathFallback() {
        QTemporaryDir root;
        QDir().mkpath(root.filePath("A"));
        auto img = makeImage(root.filePath("A/a.jpg"));
        Document d = sampleDoc(img);
        QString err;
        QVERIFY(saveDocument(d, root.filePath("A/w.nidesign"), &err));
        QVERIFY(QDir(root.path()).rename("A", "B"));
        auto loaded = loadDocument(root.filePath("B/w.nidesign"), &err);
        QVERIFY(loaded);
        QVERIFY(missingImages(*loaded).isEmpty());
        QCOMPARE(std::get<ImageElement>(loaded->pages[0].elements[0].data).path, root.filePath("B/a.jpg"));
    }
    void test_relinkSiblings() {
        QTemporaryDir root;
        QDir().mkpath(root.filePath("old"));
        QDir().mkpath(root.filePath("new"));
        QStringList names{"a.jpg", "b.jpg", "c.jpg"};
        Document d = sampleDoc(makeImage(root.filePath("old/a.jpg")));
        d.logo.enabled = false;
        d.logo.path.clear();
        for (int i = 1; i < 3; ++i) {
            Element e;
            e.id = newId();
            e.kind = ElementKind::Image;
            ImageElement ie;
            ie.path = makeImage(root.filePath("old/" + names[i]));
            e.data = ie;
            d.pages[1].elements.append(e);
        }
        for (const auto& n : names) QFile::copy(root.filePath("old/" + n), root.filePath("new/" + n));
        QDir(root.filePath("old")).removeRecursively();
        QCOMPARE(missingImages(d).size(), 3);
        QCOMPARE(relinkImage(d, root.filePath("old/a.jpg"), root.filePath("new/a.jpg")), 3);
        QVERIFY(missingImages(d).isEmpty());
    }
    void test_rejectsWrongFormat() {
        QString err;
        QJsonObject o{{"format", "x"}};
        QVERIFY(!fromJson(o, &err).has_value());
        QVERIFY(!err.isEmpty());
    }
};
QTEST_GUILESS_MAIN(TestDocument)
#include "test_document.moc"
