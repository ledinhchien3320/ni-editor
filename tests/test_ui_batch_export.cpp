#include <QtTest>
#include <QComboBox>
#include <QLineEdit>
#include <QListWidget>
#include <QMimeData>
#include <QPushButton>
#include <QTemporaryDir>
#include "dialogs.h"

using namespace ni;

class TestUiBatchExport : public QObject {
    Q_OBJECT
    QTemporaryDir tmp;
    QString touch(const QString& name) {
        QDir().mkpath(QFileInfo(tmp.filePath(name)).absolutePath());
        QFile f(tmp.filePath(name));
        f.open(QIODevice::WriteOnly);
        f.write("{}");
        return f.fileName();
    }
private slots:
    void test_listAndOptions() {
        BatchExportDialog dlg({});
        auto* go = dlg.findChild<QPushButton*>("batchStart");
        QVERIFY(go);
        QVERIFY(!go->isEnabled());  // nothing to export yet
        const QString a = touch("a.nidesign"), b = touch("b.nidesign");
        dlg.addDesigns({a, b, a, tmp.filePath("photo.jpg")});  // duplicates and non-designs are skipped
        QCOMPARE(dlg.designs(), (QStringList{a, b}));
        dlg.findChild<QLineEdit*>("batchDir")->setText(tmp.filePath("out"));
        QVERIFY(go->isEnabled());
        QVERIFY(!dlg.format().has_value());  // default: each design keeps its kind's format
        auto* fmt = dlg.findChild<QComboBox*>("batchFormat");
        fmt->setCurrentIndex(fmt->findData(int(ExportFormat::Png)));
        QCOMPARE(*dlg.format(), ExportFormat::Png);
        auto* list = dlg.findChild<QListWidget*>("batchList");
        list->item(0)->setSelected(true);
        dlg.findChild<QPushButton*>("batchRemove")->click();
        QCOMPARE(dlg.designs(), QStringList{b});
    }
    void test_folderAddsDesignsInside() {
        const QString x = touch("proj/x.nidesign"), y = touch("proj/sub/y.nidesign");
        touch("proj/note.txt");
        BatchExportDialog dlg({});
        dlg.addDesigns({tmp.filePath("proj")});
        QCOMPARE(dlg.designs().size(), 2);
        QVERIFY(dlg.designs().contains(x) && dlg.designs().contains(y));
    }
    void test_startsWithGivenDesigns() {
        const QString a = touch("c.nidesign");
        BatchExportDialog dlg({a});
        QCOMPARE(dlg.designs(), QStringList{a});
        QMimeData mime;
        mime.setUrls({QUrl::fromLocalFile(touch("d.nidesign"))});
        QVERIFY(dlg.handleMime(&mime));
        QCOMPARE(dlg.designs().size(), 2);
    }
};

QTEST_MAIN(TestUiBatchExport)
#include "test_ui_batch_export.moc"
