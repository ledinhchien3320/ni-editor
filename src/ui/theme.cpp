#include "theme.h"
#include <QAbstractButton>
#include <QApplication>
#include <QEvent>
#include <QFile>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QHash>
#include <QPainter>
#include <QPalette>
#include <QStyleFactory>
#include <QSvgRenderer>
#include "paths.h"

namespace ni {

static QString hex(const QColor& c) { return c.name(QColor::HexRgb); }

QPixmap niconPixmap(const QString& name, int size, const QColor& color) {
    static QHash<QString, QByteArray> svgs;
    if (!svgs.contains(name)) {
        QFile f(assetsDir() + "/icons/" + name + ".svg");
        svgs.insert(name, f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray());
    }
    QByteArray svg = svgs.value(name);
    svg.replace("currentColor", hex(color).toLatin1());
    const qreal dpr = qApp ? qApp->devicePixelRatio() : 1.0;
    QPixmap pm(QSize(size, size) * dpr);
    pm.fill(Qt::transparent);
    pm.setDevicePixelRatio(dpr);
    if (!svg.isEmpty()) {
        QSvgRenderer r(svg);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        r.render(&p, QRectF(0, 0, size, size));
    }
    return pm;
}

QIcon nicon(const QString& name) {
    static QHash<QString, QIcon> cache;
    if (auto it = cache.find(name); it != cache.end()) return *it;
    QIcon icon;
    for (int s : {16, 20, 24, 32}) {
        icon.addPixmap(niconPixmap(name, s, QColor(0xC9, 0xCA, 0xCF)), QIcon::Normal, QIcon::Off);
        icon.addPixmap(niconPixmap(name, s, Qt::white), QIcon::Active, QIcon::Off);
        icon.addPixmap(niconPixmap(name, s, QColor(0x5C, 0x5D, 0x63)), QIcon::Disabled, QIcon::Off);
        icon.addPixmap(niconPixmap(name, s, theme::accent), QIcon::Normal, QIcon::On);
        icon.addPixmap(niconPixmap(name, s, theme::accent), QIcon::Active, QIcon::On);
        icon.addPixmap(niconPixmap(name, s, Qt::white), QIcon::Selected, QIcon::Off);
    }
    cache.insert(name, icon);
    return icon;
}

QString themeStyleSheet() {
    using namespace theme;
    QString s = R"(
* { font-family: "Be Vietnam Pro", "Segoe UI", "Helvetica Neue"; font-size: 13px; color: @text; }
QMainWindow, QDialog { background: @bg0; }
QWidget#panel, QScrollArea#panel > QWidget > QWidget, QWidget#rail, QWidget#topbar, QWidget#bottombar { background: @bg1; }
QWidget#rail { border-right: 1px solid @border; }
QWidget#topbar { border-bottom: 1px solid @border; }
QWidget#bottombar { border-top: 1px solid @border; }
QScrollArea { border: none; background: transparent; }
QLabel#muted, QLabel[muted="true"] { color: @muted; }
QLabel#sectionTitle { color: @muted; font-size: 11px; font-weight: 600; letter-spacing: 1px; padding: 10px 0 4px 0; }
QLabel#title { font-size: 15px; font-weight: 600; }
QLabel#hero { font-size: 28px; font-weight: 300; }
QToolButton { background: transparent; border: none; border-radius: 6px; padding: 5px; }
QToolButton:hover { background: @bg2; }
QToolButton:checked { background: #33302B; }
QToolButton#railButton { padding: 8px; margin: 2px 6px; font-size: 10px; }
QToolButton#railButton:checked { background: #3A3128; }
QPushButton { background: @bg2; border: 1px solid @border; border-radius: 6px; padding: 6px 14px; }
QPushButton:hover { border-color: #4A4C53; background: #303137; }
QPushButton:pressed { background: #26272B; }
QPushButton:disabled { color: #5C5D63; }
QPushButton#primary, QPushButton[primary="true"] { background: @accent; color: #1A1205; border: none; font-weight: 600; }
QPushButton#primary:hover, QPushButton[primary="true"]:hover { background: #EDB173; }
QPushButton#primary:disabled, QPushButton[primary="true"]:disabled { background: #5A4A38; color: #2A2219; }
QLineEdit, QSpinBox, QDoubleSpinBox, QComboBox, QPlainTextEdit, QTextEdit {
  background: @bg0; border: 1px solid @border; border-radius: 6px; padding: 4px 6px; selection-background-color: @select; }
QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus, QComboBox:focus, QPlainTextEdit:focus { border-color: @accent; }
QLineEdit#search { padding: 7px 10px; border-radius: 8px; }
QSpinBox::up-button, QSpinBox::down-button, QDoubleSpinBox::up-button, QDoubleSpinBox::down-button { width: 0; border: none; }
QComboBox::drop-down { border: none; width: 18px; }
QComboBox QAbstractItemView { background: @bg1; border: 1px solid @border; selection-background-color: @bg2; }
QMenu { background: @bg1; border: 1px solid @border; padding: 4px; border-radius: 8px; }
QMenu::item { padding: 6px 24px 6px 12px; border-radius: 4px; }
QMenu::item:selected { background: @bg2; }
QMenu::separator { height: 1px; background: @border; margin: 4px 6px; }
QMenuBar { background: @bg1; }
QMenuBar::item:selected { background: @bg2; }
QToolTip { background: #0F1012; color: @text; border: 1px solid @border; padding: 4px 8px; border-radius: 4px; }
QTabWidget::pane { border: none; }
QTabBar::tab { background: transparent; padding: 7px 12px; color: @muted; border-bottom: 2px solid transparent; }
QTabBar::tab:selected { color: @text; border-bottom-color: @accent; }
QTabBar::tab:hover { color: @text; }
QListView, QListWidget, QTreeView, QTreeWidget { background: transparent; border: none; outline: none; }
QListView::item, QListWidget::item { border-radius: 8px; }
QListView::item:selected, QListWidget::item:selected { background: #34302A; }
QListView::item:hover, QListWidget::item:hover { background: @bg2; }
QTreeWidget::item { padding: 4px 2px; }
QTreeWidget::item:selected { background: #34302A; }
QScrollBar:vertical { background: transparent; width: 10px; margin: 2px; }
QScrollBar:horizontal { background: transparent; height: 10px; margin: 2px; }
QScrollBar::handle { background: #3A3C42; border-radius: 3px; min-height: 30px; min-width: 30px; }
QScrollBar::handle:hover { background: #4C4E55; }
QScrollBar::add-line, QScrollBar::sub-line, QScrollBar::add-page, QScrollBar::sub-page { background: none; border: none; width: 0; height: 0; }
QSlider::groove:horizontal { height: 4px; background: @border; border-radius: 2px; }
QSlider::sub-page:horizontal { background: @accent; border-radius: 2px; }
QSlider::handle:horizontal { background: @text; width: 12px; height: 12px; margin: -4px 0; border-radius: 6px; }
QCheckBox::indicator { width: 16px; height: 16px; border-radius: 4px; border: 1px solid #4A4C53; background: @bg0; }
QCheckBox::indicator:checked { background: @accent; border-color: @accent; }
QSplitter::handle { background: @border; }
QSplitter::handle:horizontal { width: 1px; }
QSplitter::handle:vertical { height: 1px; }
QStatusBar { background: @bg1; color: @muted; border-top: 1px solid @border; }
QGroupBox { border: 1px solid @border; border-radius: 8px; margin-top: 14px; padding-top: 6px; }
QGroupBox::title { subcontrol-origin: margin; left: 8px; color: @muted; }
QDockWidget::title { background: @bg1; padding: 6px; }
QToolButton:focus { border: 1px solid @accent; padding: 4px; }
QToolButton#railButton:focus { padding: 7px; }
QPushButton:focus { border-color: @accent; }
QPushButton#primary:focus, QPushButton[primary="true"]:focus { border: 1px solid #FFE3C2; padding: 5px 13px; }
QCheckBox:focus { color: @accent; }
QSlider::handle:horizontal:focus { background: @accent; }
QListView:focus, QListWidget:focus, QTreeView:focus, QTreeWidget:focus { border: 1px solid #4A4C53; border-radius: 8px; }
)";
    s.replace("@bg0", hex(bg0)).replace("@bg1", hex(bg1)).replace("@bg2", hex(bg2)).replace("@border", hex(border));
    s.replace("@text", hex(text)).replace("@muted", hex(muted)).replace("@accent", hex(accent)).replace("@select", hex(select));
    return s;
}

namespace {
// Icon-only buttons carry their meaning in the tooltip; give screen readers the same words as the button's name.
class AccessibleNameFromTooltip : public QObject {
public:
    using QObject::QObject;
    bool eventFilter(QObject* o, QEvent* e) override {
        if (e->type() == QEvent::Polish || e->type() == QEvent::ToolTipChange) {
            if (auto* b = qobject_cast<QAbstractButton*>(o)) {
                const bool named = !b->accessibleName().isEmpty() && b->property("niAutoName").isNull();
                if (!named && b->text().trimmed().isEmpty() && !b->toolTip().isEmpty()) {
                    b->setAccessibleName(b->toolTip());
                    b->setProperty("niAutoName", true);
                }
            }
        }
        return false;
    }
};
}  // namespace

void applyTheme(QApplication& app) {
    app.installEventFilter(new AccessibleNameFromTooltip(&app));
    app.setStyle(QStyleFactory::create("Fusion"));
    QPalette p;
    p.setColor(QPalette::Window, theme::bg0);
    p.setColor(QPalette::WindowText, theme::text);
    p.setColor(QPalette::Base, theme::bg0);
    p.setColor(QPalette::AlternateBase, theme::bg1);
    p.setColor(QPalette::Text, theme::text);
    p.setColor(QPalette::Button, theme::bg2);
    p.setColor(QPalette::ButtonText, theme::text);
    p.setColor(QPalette::Highlight, theme::select);
    p.setColor(QPalette::HighlightedText, Qt::white);
    p.setColor(QPalette::ToolTipBase, QColor(0x0F, 0x10, 0x12));
    p.setColor(QPalette::ToolTipText, theme::text);
    p.setColor(QPalette::PlaceholderText, theme::muted);
    p.setColor(QPalette::Disabled, QPalette::Text, QColor(0x5C, 0x5D, 0x63));
    p.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(0x5C, 0x5D, 0x63));
    app.setPalette(p);
    app.setStyleSheet(themeStyleSheet());
}

#ifdef Q_OS_MACOS
// Qt's default family on some setups is the generic "Sans Serif", which Core Text does not know: asking it for
// fallbacks (any Korean / Chinese glyph) then starts a downloadable-font request that blocks without a UI session.
// Start every application on a family the system really has; applyTheme() refines it afterwards.
static void useRealDefaultFamily() {
    if (!qobject_cast<QGuiApplication*>(QCoreApplication::instance())) return;
    QFont f = QGuiApplication::font();
    f.setFamilies({QStringLiteral("Helvetica Neue")});
    QGuiApplication::setFont(f);
}
Q_COREAPP_STARTUP_FUNCTION(useRealDefaultFamily)
#endif

}  // namespace ni
