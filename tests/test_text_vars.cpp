#include <QtTest>
#include "text_vars.h"

using namespace ni;

class TestTextVars : public QObject {
    Q_OBJECT
private slots:
    void test_nfdNormalizedToNfc() {
        QString nfd = QString::fromUtf8("Nguyễn");
        QString out = normalizeInput(nfd);
        QCOMPARE(out, QStringLiteral("Nguyễn"));
        QCOMPARE(out.size(), 6);
    }
    void test_trailingWhitespaceTrimmedPerLine() {
        QCOMPARE(normalizeInput("Lan  \nMinh\t"), QStringLiteral("Lan\nMinh"));
    }
    void test_resolve() {
        CoupleInfo c{"Lan", "Minh", "12.12.2026", ""};
        QCOMPARE(resolveVars("{{bride}} & {{groom}} · {{date}}", c), QStringLiteral("Lan & Minh · 12.12.2026"));
    }
    void test_emptyUsesPlaceholder() {
        CoupleInfo c;
        QCOMPARE(resolveVars("{{bride}}", c), QStringLiteral("Tên cô dâu"));
        QCOMPARE(resolveVars("{{venue}}", c), QStringLiteral("Địa điểm"));
        QCOMPARE(resolveVars("{{brideInitial}}{{groomInitial}}", c), QStringLiteral("AB"));
    }
    void test_unknownVarUntouched() { QCOMPARE(resolveVars("{{foo}}", {}), QStringLiteral("{{foo}}")); }
    void test_initials() {
        CoupleInfo c{QStringLiteral("Nguyễn Thị Lan"), QStringLiteral("Trần Minh"), "", ""};
        QCOMPARE(resolveVars("{{brideInitial}} & {{groomInitial}}", c), QStringLiteral("L & M"));
        c.bride = QStringLiteral("ánh");
        QCOMPARE(resolveVars("{{brideInitial}}", c), QStringLiteral("Á"));
    }
    void test_sourceEncodingIsUtf8() {
        // UI strings are written in Vietnamese; the compiler must read sources as UTF-8 (MSVC needs /utf-8).
        QCOMPARE(QStringLiteral("Thông tin cặp đôi"), QString::fromUtf8("Th\xc3\xb4ng tin c\xe1\xba\xb7p \xc4\x91\xc3\xb4i"));
    }
    void test_brandDefaults() {
        CoupleInfo c;
        QCOMPARE(resolveVars("{{studio}} · {{set}}", c), QStringLiteral("NAMITALY STUDIO · GLOW HOUSE"));
    }
    void test_brandCustomAndHidden() {
        CoupleInfo c;
        c.studio = QStringLiteral("Namitaly");
        c.brandSet.clear();  // cleared field hides the brand line instead of showing a placeholder
        QCOMPARE(resolveVars("{{studio}}|{{set}}", c), QStringLiteral("Namitaly|"));
    }
    void test_usedVars() {
        QCOMPARE(usedVars("{{bride}} {{date}} {{bride}}"), QStringList({"bride", "date"}));
    }
};
QTEST_GUILESS_MAIN(TestTextVars)
#include "test_text_vars.moc"
