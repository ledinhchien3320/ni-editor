#include <QtTest>
#include <QAction>
#include <QLineEdit>
#include <QListWidget>
#include "command_palette.h"
#include "text_fold.h"

using namespace ni;

class TestUiPalette : public QObject {
    Q_OBJECT
private slots:
    void test_foldIgnoresAccentsAndCase() {
        QCOMPARE(foldText(QStringLiteral("Xuất nhanh Đẹp")), QStringLiteral("xuat nhanh dep"));
        QVERIFY(foldedMatch(QStringLiteral("Xuất nhanh — Instagram"), QStringLiteral("xuat insta")));
        QVERIFY(!foldedMatch(QStringLiteral("Xuất nhanh — Instagram"), QStringLiteral("xuat story")));
    }
    void test_filterAndRun() {
        CommandPalette pal;
        int ran = 0;
        pal.addCommand(QStringLiteral("Xuất nhanh — Instagram"), QStringLiteral("Xuất"), "camera", [&] { ran = 1; });
        pal.addCommand(QStringLiteral("Xuất nhanh — Story"), QStringLiteral("Xuất"), "smartphone", [&] { ran = 2; });
        pal.addCommand(QStringLiteral("Chèn chữ: GLOW HOUSE serif"), QStringLiteral("Mẫu chữ · Hàn Quốc"), "type", [&] { ran = 3; });
        QCOMPARE(pal.visibleCount(), 3);
        pal.findChild<QLineEdit*>("paletteSearch")->setText(QStringLiteral("xuat insta"));
        QCOMPARE(pal.visibleCount(), 1);
        QTest::keyClick(pal.findChild<QLineEdit*>("paletteSearch"), Qt::Key_Return);
        QCOMPARE(ran, 1);
    }
    void test_actionsCarryShortcuts() {
        CommandPalette pal;
        QAction a(QStringLiteral("&Lưu"));
        a.setShortcut(QKeySequence(Qt::CTRL | Qt::Key_S));
        bool hit = false;
        connect(&a, &QAction::triggered, [&] { hit = true; });
        pal.addAction(&a, QStringLiteral("Tệp"));
        pal.findChild<QLineEdit*>("paletteSearch")->setText(QStringLiteral("luu"));
        QCOMPARE(pal.visibleCount(), 1);
        QVERIFY(pal.findChild<QListWidget*>("paletteList")->item(0)->text().contains("Lưu"));
        pal.runCurrent();
        QVERIFY(hit);
    }
    void test_arrowKeysMoveCurrent() {
        CommandPalette pal;
        int ran = 0;
        for (int i = 0; i < 3; ++i) pal.addCommand(QString("Lệnh %1").arg(i), {}, "zap", [&ran, i] { ran = i + 10; });
        auto* search = pal.findChild<QLineEdit*>("paletteSearch");
        QTest::keyClick(search, Qt::Key_Down);
        QTest::keyClick(search, Qt::Key_Down);
        QTest::keyClick(search, Qt::Key_Return);
        QCOMPARE(ran, 12);
    }
};

QTEST_MAIN(TestUiPalette)
#include "test_ui_palette.moc"
