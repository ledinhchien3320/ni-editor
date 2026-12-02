#include <QtTest>
#include <QLabel>
#include <QListWidget>
#include <QMimeData>
#include <QPushButton>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QToolButton>
#include "image_source.h"
#include "photo_pool_panel.h"

using namespace ni;

class TestUiPool : public QObject {
    Q_OBJECT
    QTemporaryDir tmp;
    QStringList files;
    Document doc() {
        Document d;
        d.settings.kind = DocKind::Album;
        d.settings.pageSizeMm = QSizeF(250, 350);
        d.settings.spread = true;
        d.photoPool = files;
        Page p;
        p.id = newId();
        for (const QString& f : {files[1], files[1], files[3]}) {
            Element e;
            e.id = newId();
            e.kind = ElementKind::Image;
            ImageElement im;
            im.path = f;
            e.data = im;
            p.elements << e;
        }
        d.pages << p;
        return d;
    }
private slots:
    void initTestCase() {
        for (int i = 0; i < 5; ++i) {
            QImage img(80, 60, QImage::Format_RGB32);
            img.fill(QColor::fromHsv(i * 60, 140, 200));
            files << tmp.filePath(QString("p%1.jpg").arg(i));
            img.save(files.last());
        }
    }
    void test_listsPoolWithUsage() {
        ImageProvider prov(tmp.filePath("c1"));
        PhotoPoolPanel panel(&prov);
        panel.setDocument(doc());
        QCOMPARE(panel.visiblePhotos().size(), 5);
        QCOMPARE(panel.usageOf(files[1]), 2);
        QCOMPARE(panel.usageOf(files[0]), 0);
        QVERIFY(panel.findChild<QLabel*>("poolSummary")->text().contains("3"));  // 3 not used yet
    }
    void test_filters() {
        ImageProvider prov(tmp.filePath("c2"));
        PhotoPoolPanel panel(&prov);
        panel.setDocument(doc());
        panel.findChild<QToolButton*>("filterUnused")->click();
        QCOMPARE(panel.visiblePhotos(), (QStringList{files[0], files[2], files[4]}));
        panel.findChild<QToolButton*>("filterUsed")->click();
        QCOMPARE(panel.visiblePhotos(), (QStringList{files[1], files[3]}));
        panel.findChild<QToolButton*>("filterAll")->click();
        QCOMPARE(panel.visiblePhotos().size(), 5);
    }
    void test_autoAlbumUsesWhatIsShown() {
        ImageProvider prov(tmp.filePath("c3"));
        PhotoPoolPanel panel(&prov);
        panel.setDocument(doc());
        QSignalSpy spy(&panel, &PhotoPoolPanel::autoAlbumRequested);
        panel.findChild<QToolButton*>("filterUnused")->click();
        auto* b = panel.findChild<QPushButton*>("poolAutoAlbum");
        QVERIFY(b->text().contains("3"));
        b->click();
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.first().first().toStringList(), (QStringList{files[0], files[2], files[4]}));
    }
    void test_dragOutCarriesFiles() {
        ImageProvider prov(tmp.filePath("c4"));
        PhotoPoolPanel panel(&prov);
        panel.setDocument(doc());
        auto* list = panel.findChild<QListWidget*>("poolList");
        list->item(2)->setSelected(true);
        std::unique_ptr<QMimeData> mime(panel.mimeForSelection());
        QVERIFY(mime);
        QCOMPARE(mime->urls().size(), 1);
        QCOMPARE(mime->urls().first().toLocalFile(), files[2]);
    }
    void test_dropAddsPhotos() {
        ImageProvider prov(tmp.filePath("c5"));
        PhotoPoolPanel panel(&prov);
        panel.setDocument(doc());
        QSignalSpy spy(&panel, &PhotoPoolPanel::photosDropped);
        QMimeData mime;
        mime.setUrls({QUrl::fromLocalFile(files[0]), QUrl::fromLocalFile(tmp.filePath("note.txt"))});
        QVERIFY(panel.handleMime(&mime));
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.first().first().toStringList(), QStringList{files[0]});
    }
};

QTEST_MAIN(TestUiPool)
#include "test_ui_pool.moc"
