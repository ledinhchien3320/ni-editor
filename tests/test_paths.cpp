#include <QtTest>
#include <QTemporaryDir>
#include "paths.h"

class TestPaths : public QObject {
    Q_OBJECT
private slots:
    void test_assetsDirHasManifest() {
        QVERIFY(QFile::exists(ni::assetsDir() + "/fonts/manifest.json"));
        QVERIFY(QFile::exists(ni::assetsDir() + "/templates"));
    }
    void test_prefersFolderNextToApp() {
        QTemporaryDir tmp;
        QDir(tmp.path()).mkpath("assets/fonts");
        QFile f(tmp.filePath("assets/fonts/manifest.json"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("[]");
        f.close();
        QCOMPARE(ni::assetsDirFor(tmp.path()), tmp.filePath("assets"));
        QCOMPARE(ni::assetsDirFor("/definitely/not/here"), QStringLiteral(NI_ASSETS_DIR));
    }
};
QTEST_GUILESS_MAIN(TestPaths)
#include "test_paths.moc"
