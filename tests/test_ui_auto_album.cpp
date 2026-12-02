#include <QtTest>
#include <QCheckBox>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QToolButton>
#include "auto_album_dialog.h"
#include "image_source.h"

using namespace ni;

namespace {
QVector<AlbumPhoto> day(int n) {
    QVector<AlbumPhoto> out;
    for (int i = 0; i < n; ++i) {
        AlbumPhoto p;
        p.path = QString("/shoot/%1.jpg").arg(i, 3, 10, QChar('0'));
        p.sizePx = i % 4 == 0 ? QSize(6000, 4000) : QSize(4000, 6000);
        p.taken = QDateTime(QDate(2026, 12, 7), QTime(i < n / 2 ? 8 : 17, 0)).addSecs(i * 60);
        p.rating = i == 5 ? 5 : 0;
        p.mono = i % 11 == 3;
        out << p;
    }
    return out;
}
DocSettings album() {
    DocSettings s;
    s.kind = DocKind::Album;
    s.pageSizeMm = QSizeF(250, 350);
    s.spread = true;
    return s;
}
}  // namespace

class TestUiAutoAlbum : public QObject {
    Q_OBJECT
    QTemporaryDir tmp;
    TemplateLibrary lib;
private slots:
    void initTestCase() { lib.loadDir(QString(NI_ASSETS_DIR) + "/templates", nullptr); }
    void test_showsThePlanAndItsRhythm() {
        ImageProvider prov(tmp.filePath("c"));
        AutoAlbumDialog d(&lib, album(), &prov);
        d.setPhotos(day(60));
        const AlbumPlan plan = d.plan();
        QVERIFY(!plan.spreads.isEmpty());
        QCOMPARE(d.findChild<QLabel*>("statSpreads")->text(), QString::number(plan.spreads.size()));
        QCOMPARE(d.findChild<QLabel*>("statPages")->text(), QString::number(plan.spreads.size() * 2));
        QCOMPARE(d.findChild<QLabel*>("statChapters")->text(), QStringLiteral("2"));
        auto* rhythm = d.findChild<RhythmStrip*>("rhythm");
        QVERIFY(rhythm);
        QCOMPARE(rhythm->barCount(), int(plan.spreads.size()));
        QVERIFY(d.findChild<QPushButton*>("applyButton")->text().contains(QString::number(plan.spreads.size())));
    }
    void test_densityAndCountReplan() {
        ImageProvider prov(tmp.filePath("c2"));
        AutoAlbumDialog d(&lib, album(), &prov);
        d.setPhotos(day(60));
        d.findChild<QToolButton*>("densityDense")->click();
        const int dense = int(d.plan().spreads.size());
        d.findChild<QToolButton*>("densityAiry")->click();
        QVERIFY(int(d.plan().spreads.size()) > dense);
        d.findChild<QCheckBox*>("spreadsAuto")->setChecked(false);
        d.findChild<QSpinBox*>("spreadsSpin")->setValue(14);
        QVERIFY(std::abs(int(d.plan().spreads.size()) - 14) <= 1);
        QCOMPARE(d.options().spreads, 14);
    }
    void test_storyOptionsFlowIntoThePlanner() {
        ImageProvider prov(tmp.filePath("c3"));
        AutoAlbumDialog d(&lib, album(), &prov);
        d.setPhotos(day(40));
        d.findChild<QCheckBox*>("chaptersCheck")->setChecked(false);
        QCOMPARE(d.plan().chapters.size(), 1);
        d.findChild<QCheckBox*>("heroCheck")->setChecked(false);
        QVERIFY(!d.options().starHeroes);
        d.findChild<QCheckBox*>("monoCheck")->setChecked(false);
        QVERIFY(!d.options().monoTogether);
        d.findChild<QSpinBox*>("maxPer")->setValue(3);
        for (const auto& s : d.plan().spreads) QVERIFY(s.images.size() <= 3);
    }
    void test_appendModeAndNotes() {
        ImageProvider prov(tmp.filePath("c4"));
        AutoAlbumDialog d(&lib, album(), &prov);
        d.setPhotos(day(50));
        QVERIFY(!d.appendMode());
        d.findChild<QToolButton*>("modeAppend")->click();
        QVERIFY(d.appendMode());
        d.findChild<QCheckBox*>("spreadsAuto")->setChecked(false);
        d.findChild<QSpinBox*>("spreadsSpin")->setValue(8);  // too few for openers + heroes + B&W pages
        QVERIFY(d.findChild<QLabel*>("notes")->isVisibleTo(&d));
        QVERIFY(!d.findChild<QLabel*>("notes")->text().isEmpty());
    }
    void test_loadsFilesInTheBackground() {
        QStringList files;
        for (int i = 0; i < 6; ++i) {
            QImage img(60, 40, QImage::Format_RGB32);
            img.fill(i % 2 ? Qt::gray : QColor(200, 80, 60));
            files << tmp.filePath(QString("f%1.jpg").arg(i));
            img.save(files.last());
        }
        ImageProvider prov(tmp.filePath("c5"));
        AutoAlbumDialog d(&lib, album(), &prov);
        d.loadPhotos(files);
        QTRY_COMPARE_WITH_TIMEOUT(d.photoCount(), 6, 10000);
        QVERIFY(!d.plan().spreads.isEmpty());
    }
};

QTEST_MAIN(TestUiAutoAlbum)
#include "test_ui_auto_album.moc"
