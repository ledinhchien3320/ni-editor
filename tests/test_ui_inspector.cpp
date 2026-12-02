#include <QtTest>
#include <QSettings>
#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QToolButton>
#include "color_picker.h"
#include "document_model.h"
#include "font_library.h"
#include "properties_panel.h"

using namespace ni;

class TestUiInspector : public QObject {
    Q_OBJECT
    FontLibrary fonts;
    static Document doc() {
        Document d;
        d.settings.kind = DocKind::PhotoDecor;
        d.settings.pageSizeMm = QSizeF(300, 200);
        Page p;
        p.id = "p";
        for (const QString id : {"a", "b"}) {
            Element t;
            t.id = id;
            t.kind = ElementKind::Text;
            t.rectMm = id == "a" ? QRectF(10, 10, 100, 30) : QRectF(20, 45, 80, 12);
            TextStyle st;
            st.sizePt = id == "a" ? 30 : 12;
            t.data = TextElement{id == "a" ? "GLOW HOUSE" : "namitaly", st};
            t.groupId = "g";
            p.elements << t;
        }
        d.pages << p;
        return d;
    }
    static const Element& el(DocumentModel& m, const QString& id) {
        for (const auto& e : m.doc().pages[0].elements) if (e.id == id) return e;
        qFatal("missing");
        return m.doc().pages[0].elements[0];
    }
    static TextStyle style(DocumentModel& m, const QString& id) { return std::get<TextElement>(el(m, id).data).style; }

private slots:
    void initTestCase() {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName("Namitaly");  // QSettings needs a name on Windows (registry)
        QCoreApplication::setApplicationName("NI Editor Test Inspector");
        QSettings().remove("favoriteTemplates");
        QSettings().remove("recentColors");
        QSettings().clear();
        QVERIFY(fonts.loadBundled(QString(NI_ASSETS_DIR) + "/fonts", nullptr));
    }
    void test_pickerHexAndRecents() {
        ColorPicker p;
        QSignalSpy changed(&p, &ColorPicker::colorChanged);
        p.setColor(QColor("#E3A35F"));
        auto* hex = p.findChild<QLineEdit*>("hexEdit");
        QVERIFY(hex);
        QCOMPARE(hex->text().toUpper(), QStringLiteral("E3A35F"));
        hex->setText("1E1E1E");
        emit hex->editingFinished();
        QCOMPARE(p.color(), QColor("#1E1E1E"));
        QVERIFY(changed.count() >= 1);
        QVERIFY(ColorPicker::recentColors().contains(QColor("#1E1E1E")));
    }
    void test_hexFieldRecolorsWholeSelection() {
        DocumentModel m(doc());
        PropertiesPanel panel(&m, &fonts, nullptr);
        panel.setSelection(0, {"a", "b"});
        auto* hex = panel.findChild<QLineEdit*>("textColorHex");
        QVERIFY(hex);
        hex->setText("#C9A46A");
        emit hex->editingFinished();
        QCOMPARE(style(m, "a").color, QColor("#C9A46A"));
        QCOMPARE(style(m, "b").color, QColor("#C9A46A"));
        QCOMPARE(m.undoStack()->count(), 1);
    }
    void test_lockedRatioKeepsProportions() {
        DocumentModel m(doc());
        PropertiesPanel panel(&m, &fonts, nullptr);
        panel.setSelection(0, {"a"});
        auto* lock = panel.findChild<QToolButton*>("ratioLock");
        QVERIFY(lock);
        lock->setChecked(true);
        panel.findChild<QDoubleSpinBox*>("wSpin")->setValue(200);
        QCOMPARE(el(m, "a").rectMm.size(), QSizeF(200, 60));
    }
    void test_groupScaleFieldScalesType() {
        DocumentModel m(doc());
        PropertiesPanel panel(&m, &fonts, nullptr);
        panel.setSelection(0, {"a", "b"});
        auto* scale = panel.findChild<QDoubleSpinBox*>("groupScale");
        QVERIFY(scale);
        QCOMPARE(scale->value(), 100.0);
        scale->setValue(150);
        QCOMPARE(style(m, "a").sizePt, 45.0);
        QCOMPARE(style(m, "b").sizePt, 18.0);
        QCOMPARE(el(m, "a").rectMm.topLeft(), QPointF(10, 10));  // scaled from the group's top-left
        QCOMPARE(scale->value(), 100.0);                         // the field reads relative to the new size again
    }
    void test_sizeFieldScalesMixedSizesTogether() {
        DocumentModel m(doc());
        PropertiesPanel panel(&m, &fonts, nullptr);
        panel.setSelection(0, {"a"});
        auto* size = panel.findChild<QDoubleSpinBox*>("sizeSpin");
        size->setValue(36);
        QCOMPARE(style(m, "a").sizePt, 36.0);
        QCOMPARE(style(m, "b").sizePt, 12.0);  // only the selected part
    }
};

QTEST_MAIN(TestUiInspector)
#include "test_ui_inspector.moc"
