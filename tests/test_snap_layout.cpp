#include <QtTest>
#include <QTemporaryDir>
#include "auto_layout.h"
#include "image_source.h"
#include "snapping.h"
#include "template.h"

using namespace ni;

class TestSnapLayout : public QObject {
    Q_OBJECT
    QTemporaryDir tmp;
    const QRectF page{0, 0, 300, 200};
private slots:
    void test_snapToPageCenter() {
        SnapResult r = snapMove(QRectF(98.5 + 0, 40, 100, 50), {}, page, 5, 2);  // center x 148.5 vs 150
        QCOMPARE(r.rect.center().x(), 150.0);
        QCOMPARE(r.rect.y(), 40.0);
        QCOMPARE(r.guides.size(), 1);
        QCOMPARE(r.guides[0].orientation, Qt::Vertical);
        QCOMPARE(r.guides[0].posMm, 150.0);
    }
    void test_noSnapBeyondThreshold() {
        SnapResult r = snapMove(QRectF(90, 40, 100, 50), {}, page, 5, 2);
        QCOMPARE(r.rect, QRectF(90, 40, 100, 50));
        QVERIFY(r.guides.isEmpty());
    }
    void test_snapToSafeMargin() {
        SnapResult r = snapMove(QRectF(6.2, 30, 50, 50), {}, page, 5, 2);
        QCOMPARE(r.rect.x(), 5.0);
    }
    void test_snapToOtherEdge() {
        SnapResult r = snapMove(QRectF(30, 101.5, 40, 30), {QRectF(20, 20, 60, 80)}, page, 5, 2);  // top near other's bottom (100)
        QCOMPARE(r.rect.top(), 100.0);
        QVERIFY(std::any_of(r.guides.begin(), r.guides.end(), [](const SnapGuide& g) { return g.orientation == Qt::Horizontal && g.posMm == 100.0; }));
    }
    void test_resizeSnapsOnlyActiveEdge() {
        SnapResult r = snapResize(QRectF(10.7, 30, 138.6, 50), Qt::RightEdge, {}, page, 5, 2);  // right 149.3 -> 150; left stays
        QCOMPARE(r.rect.left(), 10.7);
        QCOMPARE(r.rect.right(), 150.0);
    }
    void test_planUsesAllImagesInOrder() {
        TemplateLibrary lib;
        lib.loadDir(QString(NI_ASSETS_DIR) + "/templates", nullptr);
        QVector<ImageInfo> imgs;
        for (int i = 0; i < 23; ++i) {
            ImageInfo inf;
            inf.path = QString("/photos/%1.jpg").arg(i, 2, 10, QChar('0'));
            inf.exists = true;
            inf.sizePx = (i % 3 == 0) ? QSize(4000, 6000) : QSize(6000, 4000);
            imgs.append(inf);
        }
        DocSettings s;
        s.kind = DocKind::Album;
        s.pageSizeMm = QSizeF(300, 400);
        s.spread = true;
        const auto plans = planAlbum(imgs, lib, s, 4);
        QStringList all;
        QString prev;
        for (const auto& p : plans) {
            const Template* t = lib.byId(p.templateId);
            QVERIFY(t);
            QVERIFY(t->spread);
            QVERIFY(qAbs(t->aspect - 1.5) < 0.05);
            QVERIFY(p.images.size() <= 4);
            QCOMPARE(p.images.size(), t->imageCount);
            QVERIFY2(p.templateId != prev, qPrintable(p.templateId));
            prev = p.templateId;
            all += p.images;
        }
        QStringList expected;
        for (const auto& i : imgs) expected << i.path;
        QCOMPARE(all, expected);
        QVERIFY(lib.byId(plans.first().templateId)->tags.contains("intro"));
    }
    void test_planOrientationMatch() {
        TemplateLibrary lib;
        lib.loadDir(QString(NI_ASSETS_DIR) + "/templates", nullptr);
        QVector<ImageInfo> imgs;
        for (int i = 0; i < 3; ++i) {
            ImageInfo inf;
            inf.path = QString("/p/%1.jpg").arg(i);
            inf.exists = true;
            inf.sizePx = QSize(4000, 6000);  // all portrait
            imgs.append(inf);
        }
        DocSettings s;
        s.kind = DocKind::Album;
        s.pageSizeMm = QSizeF(300, 400);
        s.spread = true;
        const auto plans = planAlbum(imgs, lib, s, 2);
        for (const auto& p : plans) {
            const Template* t = lib.byId(p.templateId);
            if (p.images.size() != 2) continue;
            for (const auto& f : t->frames) QVERIFY2(f.orientation != "landscape", qPrintable(t->id));
        }
    }
};
QTEST_GUILESS_MAIN(TestSnapLayout)
#include "test_snap_layout.moc"
