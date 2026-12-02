#include <QtTest>
#include <QSet>
#include "album_planner.h"

using namespace ni;

namespace {
TemplateLibrary& lib() {
    static TemplateLibrary l;
    static bool loaded = false;
    if (!loaded) {
        l.loadDir(QString(NI_ASSETS_DIR) + "/templates", nullptr);
        loaded = true;
    }
    return l;
}
DocSettings album2535() {
    DocSettings s;
    s.kind = DocKind::Album;
    s.pageSizeMm = QSizeF(250, 350);
    s.spread = true;
    return s;
}
// A wedding day: getting ready 08:00 (12), tea ceremony 10:30 (14), reception 18:00 (16); a few B&W, a few starred.
QVector<AlbumPhoto> weddingDay() {
    QVector<AlbumPhoto> out;
    const QDateTime day(QDate(2026, 12, 7), QTime(0, 0));
    int n = 0;
    auto block = [&](QTime start, int count) {
        for (int i = 0; i < count; ++i, ++n) {
            AlbumPhoto p;
            p.path = QString("/shoot/IMG_%1.jpg").arg(n, 4, 10, QChar('0'));
            p.sizePx = n % 3 == 0 ? QSize(6000, 4000) : QSize(4000, 6000);
            p.taken = QDateTime(day.date(), start).addSecs(i * 90);
            p.mono = n % 9 == 4;
            p.rating = (n == 7 || n == 20) ? 5 : (n % 5 == 0 ? 3 : 0);
            out << p;
        }
    };
    block(QTime(8, 0), 12);
    block(QTime(10, 30), 14);
    block(QTime(18, 0), 16);
    std::reverse(out.begin(), out.end());  // given out of order on purpose
    return out;
}
QStringList flat(const AlbumPlan& p) {
    QStringList all;
    for (const auto& s : p.spreads) all += s.images;
    return all;
}
}  // namespace

class TestAlbumPlanner : public QObject {
    Q_OBJECT
private slots:
    void test_everyPhotoOnceInTimeOrder() {
        const auto photos = weddingDay();
        const AlbumPlan plan = planAlbumSmart(photos, lib(), album2535(), {});
        QVERIFY(!plan.spreads.isEmpty());
        QStringList sorted;
        auto byTime = photos;
        std::sort(byTime.begin(), byTime.end(), [](const AlbumPhoto& a, const AlbumPhoto& b) { return a.taken < b.taken; });
        // B&W photos are gathered at the end of their chapter, so compare as sets and check colour order separately
        const QStringList all = flat(plan);
        QCOMPARE(QSet<QString>(all.begin(), all.end()).size(), photos.size());
        QCOMPARE(flat(plan).size(), photos.size());
        QStringList colourSeen, colourExpected;
        for (const auto& p : byTime) if (!p.mono) colourExpected << p.path;
        for (const QString& f : flat(plan))
            for (const auto& p : photos) if (p.path == f && !p.mono) colourSeen << f;
        QCOMPARE(colourSeen, colourExpected);
    }
    void test_spreadsFitTheirTemplates() {
        const AlbumPlan plan = planAlbumSmart(weddingDay(), lib(), album2535(), {});
        QString prev;
        for (const auto& s : plan.spreads) {
            const Template* t = lib().byId(s.templateId);
            QVERIFY(t);
            QVERIFY(t->spread);
            QVERIFY(t->tags.contains("25x35-p"));
            QCOMPARE(t->imageCount, s.images.size());
            QVERIFY(!t->tags.contains("bìa"));
            QVERIFY2(s.templateId != prev, qPrintable(s.templateId));
            prev = s.templateId;
        }
    }
    void test_chaptersFollowTimeGaps() {
        const AlbumPlan plan = planAlbumSmart(weddingDay(), lib(), album2535(), {});
        QCOMPARE(plan.chapters.size(), 3);
        QCOMPARE(plan.chapters[0].start.time(), QTime(8, 0));
        QCOMPARE(plan.chapters[1].start.time(), QTime(10, 30));
        QCOMPARE(plan.chapters[2].photos, 16);
        int last = 0;
        for (const auto& s : plan.spreads) {  // never mixes chapters, never goes back
            QVERIFY(s.chapter >= last);
            last = s.chapter;
        }
        AlbumOptions off;
        off.chapters = false;
        QCOMPARE(planAlbumSmart(weddingDay(), lib(), album2535(), off).chapters.size(), 1);
    }
    void test_blackAndWhiteKeptTogether() {
        const auto photos = weddingDay();
        const AlbumPlan plan = planAlbumSmart(photos, lib(), album2535(), {});
        QHash<QString, bool> mono;
        for (const auto& p : photos) mono[p.path] = p.mono;
        int monoSpreads = 0;
        for (const auto& s : plan.spreads) {
            int m = 0;
            for (const QString& f : s.images) m += mono[f];
            QVERIFY2(m == 0 || m == s.images.size(), "a spread mixes colour and B&W");
            monoSpreads += m > 0;
            QCOMPARE(s.mono, m > 0);
        }
        QVERIFY(monoSpreads >= 1);
    }
    void test_starredPhotosGetTheirOwnSpread() {
        const AlbumPlan plan = planAlbumSmart(weddingDay(), lib(), album2535(), {});
        for (const QString hero : {"/shoot/IMG_0007.jpg", "/shoot/IMG_0020.jpg"}) {
            bool found = false;
            for (const auto& s : plan.spreads)
                if (s.images.contains(hero)) {
                    found = true;
                    QCOMPARE(s.images.size(), 1);
                    QVERIFY(s.hero);
                }
            QVERIFY(found);
        }
    }
    void test_requestedSpreadCountAndRange() {
        AlbumOptions o;
        o.spreads = 12;
        o.minPerSpread = 2;
        o.maxPerSpread = 6;
        const AlbumPlan plan = planAlbumSmart(weddingDay(), lib(), album2535(), o);
        QVERIFY2(std::abs(int(plan.spreads.size()) - 12) <= 1, qPrintable(QString::number(plan.spreads.size())));
        for (const auto& s : plan.spreads)
            if (!s.hero) QVERIFY2(s.images.size() >= 2 && s.images.size() <= 6, qPrintable(QString::number(s.images.size())));
        QCOMPARE(plan.minPer, 1);  // heroes are single
        QVERIFY(plan.maxPer <= 6);
    }
    void test_densityChangesTheAlbumLength() {
        AlbumOptions airy, dense;
        airy.density = AlbumDensity::Airy;
        dense.density = AlbumDensity::Dense;
        QVERIFY(planAlbumSmart(weddingDay(), lib(), album2535(), airy).spreads.size() >
                planAlbumSmart(weddingDay(), lib(), album2535(), dense).spreads.size());
    }
    void test_rhythmAndVariety() {
        const AlbumPlan plan = planAlbumSmart(weddingDay(), lib(), album2535(), {});
        int sameNeighbours = 0;
        QSet<QString> templates;
        for (int i = 0; i < plan.spreads.size(); ++i) {
            templates << plan.spreads[i].templateId;
            if (i && plan.spreads[i].images.size() == plan.spreads[i - 1].images.size()) ++sameNeighbours;
        }
        QVERIFY2(sameNeighbours * 2 < plan.spreads.size(), "pages all feel the same");
        QVERIFY2(templates.size() * 10 >= plan.spreads.size() * 7, "too many repeated layouts");
    }
    void test_chapterOpensWithChapterLayout() {
        const AlbumPlan plan = planAlbumSmart(weddingDay(), lib(), album2535(), {});
        for (const auto& c : plan.chapters) {
            if (c.index == 0) continue;
            const Template* t = lib().byId(plan.spreads[c.firstSpread].templateId);
            QVERIFY2(t->tags.contains("chương"), qPrintable(t->id + " " + t->name));
        }
        QVERIFY(lib().byId(plan.spreads.first().templateId)->tags.contains("intro"));
    }
    void test_suggestionsMatchThePagesPhotos() {
        Document d;
        d.settings = album2535();
        Page p;
        p.id = newId();
        for (int i = 0; i < 4; ++i) {
            Element e;
            e.id = newId();
            e.kind = ElementKind::Image;
            e.rectMm = QRectF(20 + i * 60, 20, 50, 70);
            ImageElement im;
            im.path = QString("/x/%1.jpg").arg(i);
            e.data = im;
            p.elements << e;
        }
        Element empty;  // an empty frame does not count
        empty.id = newId();
        empty.kind = ElementKind::Image;
        empty.data = ImageElement{};
        p.elements << empty;
        d.pages << p;
        const auto list = suggestLayouts(lib(), d, 0, {true, false, false, true}, 12);
        QVERIFY(list.size() >= 8);
        QVERIFY(list.size() <= 12);
        QSet<QString> ids;
        for (const Template* t : list) {
            QCOMPARE(t->imageCount, 4);
            QVERIFY(t->spread);
            QVERIFY(t->tags.contains("25x35-p"));
            QVERIFY(!t->tags.contains("bìa"));
            ids << t->id;
        }
        QCOMPARE(ids.size(), list.size());
        d.pages[0].elements.clear();
        QVERIFY(suggestLayouts(lib(), d, 0, {}, 12).isEmpty());
    }
    void test_deterministicAndEmpty() {
        const auto a = planAlbumSmart(weddingDay(), lib(), album2535(), {});
        const auto b = planAlbumSmart(weddingDay(), lib(), album2535(), {});
        QCOMPARE(a.spreads.size(), b.spreads.size());
        for (int i = 0; i < a.spreads.size(); ++i) QCOMPARE(a.spreads[i].templateId, b.spreads[i].templateId);
        QVERIFY(planAlbumSmart({}, lib(), album2535(), {}).spreads.isEmpty());
    }
};

QTEST_MAIN(TestAlbumPlanner)
#include "test_album_planner.moc"
