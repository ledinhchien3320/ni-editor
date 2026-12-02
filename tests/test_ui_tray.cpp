#include <QtTest>
#include <QMimeData>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QUrl>
#include "canvas_view.h"
#include "document_json.h"
#include "main_window.h"
#include "photo_tray.h"
#include "photo_tray_widget.h"
#include "welcome_screen.h"

using namespace ni;

class TestUiTray : public QObject {
    Q_OBJECT
    QTemporaryDir tmp;
    FontLibrary fonts;

    QString makePhoto(const QString& rel, QSize size = {600, 400}) {
        const QString p = tmp.filePath(rel);
        QDir().mkpath(QFileInfo(p).absolutePath());
        QImage img(size, QImage::Format_RGB32);
        img.fill(QColor(90, 110, 130));
        img.save(p);
        return p;
    }
    static int decorCount(const Document& d) { return int(d.pages[0].elements.size()) - 1; }
    static QString firstTextTemplate(MainWindow& w) { return w.templateLibrary().query("text").first()->id; }

private slots:
    void initTestCase() {
        QStandardPaths::setTestModeEnabled(true);
        QVERIFY(fonts.loadBundled(QString(NI_ASSETS_DIR) + "/fonts", nullptr));
    }

    void test_dropFolderOnTrayAddsPhotos() {
        const QString a = makePhoto("drop/IMG_1.jpg"), b = makePhoto("drop/IMG_2.jpg");
        ImageProvider prov(tmp.filePath("cache"));
        PhotoTrayWidget tray(&prov);
        QSignalSpy added(&tray, &PhotoTrayWidget::photosAdded);
        QMimeData mime;
        mime.setUrls({QUrl::fromLocalFile(tmp.filePath("drop"))});
        QDragEnterEvent enter(QPoint(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, {});
        QApplication::sendEvent(&tray, &enter);
        QVERIFY(enter.isAccepted());
        QDropEvent drop(QPointF(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, {});
        QApplication::sendEvent(&tray, &drop);
        QCOMPARE(tray.photos(), QStringList({a, b}));
        QCOMPARE(added.count(), 1);
    }
    void test_welcomeUntilWorkStarts() {
        MainWindow w(&fonts);
        QVERIFY(w.isWelcomeVisible());
        w.openPhotos({makePhoto("wel/IMG_1.jpg")});
        QVERIFY(!w.isWelcomeVisible());
        QCOMPARE(w.document().settings.kind, DocKind::PhotoDecor);
    }
    void test_saveAndNextExportsInBackgroundAndMovesOn() {
        const QString p1 = makePhoto("flow/IMG_1.jpg"), p2 = makePhoto("flow/IMG_2.jpg", {400, 600});
        MainWindow w(&fonts);
        w.openPhotos({p1, p2});
        QCOMPARE(w.trayWidget()->currentPhoto(), p1);
        w.insertTextDecor(firstTextTemplate(w));
        const int parts = decorCount(w.document());
        QVERIFY(parts >= 2);
        QSignalSpy done(w.exportQueue(), &ExportQueue::finished);
        w.saveAndNext();
        QCOMPARE(w.trayWidget()->currentPhoto(), p2);  // moved on before the export finished
        QCOMPARE(std::get<ImageElement>(w.document().pages[0].elements[0].data).path, p2);
        QVERIFY(QFile::exists(trayPaths(p1).designFile));
        QVERIFY(done.count() > 0 || done.wait(20000));
        QVERIFY(QFile::exists(trayPaths(p1).exportFile));
        QCOMPARE(trayStatus(p1), TrayStatus::Done);
        // reopening the first photo brings its decor back for further edits
        w.openTrayPhoto(p1);
        QCOMPARE(decorCount(w.document()), parts);
    }
    void test_syncGivesSelectedPhotosTheSameDecor() {
        const QString p1 = makePhoto("sync/IMG_1.jpg"), p2 = makePhoto("sync/IMG_2.jpg"), p3 = makePhoto("sync/IMG_3.jpg", {400, 600});
        MainWindow w(&fonts);
        w.openPhotos({p1, p2, p3});
        w.insertTextDecor(firstTextTemplate(w));
        const int parts = decorCount(w.document());
        QSignalSpy done(w.exportQueue(), &ExportQueue::finished);
        w.syncTo({p2, p3});
        while (done.count() < 2) QVERIFY(done.wait(20000));
        for (const QString& p : {p2, p3}) {
            QVERIFY(QFile::exists(trayPaths(p).exportFile));
            QString err;
            const auto d = loadDocument(trayPaths(p).designFile, &err);
            QVERIFY2(d, qPrintable(err));
            QCOMPARE(decorCount(*d), parts);
            QCOMPARE(std::get<ImageElement>(d->pages[0].elements[0].data).path, p);
        }
        QCOMPARE(w.trayWidget()->currentPhoto(), p1);  // syncing does not leave the photo being edited
    }
    void test_dropPhotosOnWelcomeOpensThem() {
        const QString p = makePhoto("wdrop/IMG_9.jpg");
        MainWindow w(&fonts);
        QMimeData mime;
        mime.setUrls({QUrl::fromLocalFile(p)});
        QSignalSpy dropped(w.welcomeScreen(), &WelcomeScreen::photosDropped);
        QDragEnterEvent enter(QPoint(20, 20), Qt::CopyAction, &mime, Qt::LeftButton, {});
        QApplication::sendEvent(w.welcomeScreen(), &enter);
        QVERIFY(enter.isAccepted());
        QDropEvent drop(QPointF(20, 20), Qt::CopyAction, &mime, Qt::LeftButton, {});
        QApplication::sendEvent(w.welcomeScreen(), &drop);
        QCOMPARE(dropped.count(), 1);
        QVERIFY(!w.isWelcomeVisible());
        QCOMPARE(w.trayWidget()->photos(), QStringList({p}));
    }
};

QTEST_MAIN(TestUiTray)
#include "test_ui_tray.moc"
