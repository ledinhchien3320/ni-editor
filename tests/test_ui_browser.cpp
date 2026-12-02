#include <QtTest>
#include <QSettings>
#include <QLineEdit>
#include <QListWidget>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QToolButton>
#include "template.h"
#include "template_browser.h"

using namespace ni;

class TestUiBrowser : public QObject {
    Q_OBJECT
    QTemporaryDir tmp;
    TemplateLibrary lib;
    static const QStringList& styles() {
        static const QStringList s{"Hàn Quốc", "Trung Quốc", "Việt Nam", "Tạp chí", "Viết tay", "Tối giản", "Phóng sự", "Nghi lễ"};
        return s;
    }

private slots:
    void initTestCase() {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName("Namitaly");  // QSettings needs a name on Windows (registry)
        QCoreApplication::setApplicationName("NI Editor Test Browser");
        QSettings().remove("favoriteTemplates");
        QSettings().remove("recentColors");
        QSettings().clear();
        lib.loadDir(QString(NI_ASSETS_DIR) + "/templates", nullptr);
    }
    void test_textSortedByStyleAndFilteredByChip() {
        ImageProvider prov(tmp.filePath("c1"));
        TemplateBrowser b(&lib, &prov);
        b.showKind("text");
        QStringList ids = b.itemIds("text");
        QCOMPARE(ids.size(), int(lib.query("text").size()));
        int last = -1;
        for (const QString& id : ids) {
            int idx = -1;
            for (int i = 0; i < styles().size(); ++i) if (lib.byId(id)->tags.contains(styles()[i])) idx = i;
            QVERIFY2(idx >= last, qPrintable(id));  // grouped in style order
            last = idx;
        }
        int same = 0;  // neighbours inside one style should not repeat the same composition
        for (int i = 1; i < ids.size(); ++i) same += layoutSignature(*lib.byId(ids[i])) == layoutSignature(*lib.byId(ids[i - 1]));
        QVERIFY2(same * 4 <= ids.size(), qPrintable(QString::number(same) + " of " + QString::number(ids.size())));
        b.setStyleFilter("Trung Quốc");
        ids = b.itemIds("text");
        QVERIFY(ids.size() >= 12);
        for (const QString& id : ids) QVERIFY(lib.byId(id)->tags.contains("Trung Quốc"));
    }
    void test_searchMatchesWordsInsideTemplates() {
        ImageProvider prov(tmp.filePath("c2"));
        TemplateBrowser b(&lib, &prov);
        auto* search = b.findChild<QLineEdit*>("search");
        QVERIFY(search);
        search->setText("glow house");
        QTRY_VERIFY(b.itemIds("text").size() < int(lib.query("text").size()));  // search runs after a short typing pause
        QVERIFY(b.itemIds("text").size() >= 30);
        for (const QString& id : b.itemIds("text")) {
            const Template* t = lib.byId(id);
            QString all = t->name + " " + t->tags.join(' ');
            for (const auto& x : t->texts) all += " " + x.text;
            QVERIFY2(all.contains("glow house", Qt::CaseInsensitive) || all.contains("glowhouse", Qt::CaseInsensitive), qPrintable(id));  // #glowhouse counts
        }
    }
    void test_favoritesPersist() {
        const QString id = lib.query("text").first()->id;
        {
            ImageProvider prov(tmp.filePath("c3"));
            TemplateBrowser b(&lib, &prov);
            QVERIFY(!b.isFavorite(id));
            b.toggleFavorite(id);
            QVERIFY(b.isFavorite(id));
            QCOMPARE(b.itemIds("favorites"), QStringList({id}));
        }
        ImageProvider prov(tmp.filePath("c4"));
        TemplateBrowser again(&lib, &prov);
        QCOMPARE(again.itemIds("favorites"), QStringList({id}));
    }
    void test_decorTabInsertsOrnaments() {
        ImageProvider prov(tmp.filePath("c5"));
        TemplateBrowser b(&lib, &prov);
        QVERIFY(b.itemIds("decor").size() >= 20);
        QSignalSpy spy(&b, &TemplateBrowser::insertDecoration);
        b.showKind("decor");
        auto* list = b.findChild<QListWidget*>("list-decor");
        QVERIFY(list);
        emit list->itemActivated(list->item(0));
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.first().first().toString(), b.itemIds("decor").first());
    }
    void test_hoverAsksForPreview() {
        ImageProvider prov(tmp.filePath("c6"));
        TemplateBrowser b(&lib, &prov);
        b.resize(380, 700);
        b.show();
        QVERIFY(QTest::qWaitForWindowExposed(&b));
        b.showKind("text");
        auto* list = b.findChild<QListWidget*>("list-text");
        QSignalSpy preview(&b, &TemplateBrowser::previewRequested);
        QSignalSpy cleared(&b, &TemplateBrowser::previewCleared);
        emit list->itemEntered(list->item(0));
        QVERIFY(preview.wait(1500));
        QCOMPARE(preview.first().first().toString(), list->item(0)->data(Qt::UserRole).toString());
        QEvent leave(QEvent::Leave);
        QApplication::sendEvent(list->viewport(), &leave);
        QVERIFY(cleared.count() >= 1);
    }
    void test_thumbnailKeyFollowsContent() {
        Template t = *lib.query("text").first();
        const QString k1 = TemplateBrowser::thumbKey(t);
        t.texts[0].text = "something else";
        QVERIFY(TemplateBrowser::thumbKey(t) != k1);  // edited templates never show a stale cached thumbnail
    }
};

QTEST_MAIN(TestUiBrowser)
#include "test_ui_browser.moc"
