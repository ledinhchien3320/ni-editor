#include "color_picker.h"
#include <QApplication>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScreen>
#include <QSettings>
#include <QSpinBox>
#include <QToolButton>
#include <QVBoxLayout>
#include "theme.h"

namespace ni {

QColor parseHexColor(const QString& s, bool* ok) {
    QString t = s.trimmed();
    if (t.startsWith('#')) t.remove(0, 1);
    QColor c;
    if (t.size() == 6 || t.size() == 8) c = QColor("#" + t);
    else if (t.size() == 3) c = QColor("#" + QString(t[0]) + t[0] + t[1] + t[1] + t[2] + t[2]);
    if (ok) *ok = c.isValid();
    return c;
}

static void drawChecker(QPainter& p, const QRect& r) {
    const int s = 5;
    for (int y = r.top(); y < r.bottom(); y += s)
        for (int x = r.left(); x < r.right(); x += s)
            p.fillRect(QRect(x, y, s, s).intersected(r), ((x / s + y / s) % 2) ? QColor(200, 200, 200) : QColor(245, 245, 245));
}

class SvSquare : public QWidget {
public:
    explicit SvSquare(ColorPicker* p) : QWidget(p), m_p(p) { setMinimumSize(220, 150); setCursor(Qt::CrossCursor); }
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r = rect().adjusted(1, 1, -1, -1);
        QPainterPath clip;
        clip.addRoundedRect(r, 6, 6);
        p.setClipPath(clip);
        p.fillRect(r, QColor::fromHsvF(std::max(0.0f, m_p->m_color.hsvHueF()), 1, 1));
        QLinearGradient w(r.topLeft(), r.topRight());
        w.setColorAt(0, Qt::white);
        w.setColorAt(1, QColor(255, 255, 255, 0));
        p.fillRect(r, w);
        QLinearGradient b(r.topLeft(), r.bottomLeft());
        b.setColorAt(0, QColor(0, 0, 0, 0));
        b.setColorAt(1, Qt::black);
        p.fillRect(r, b);
        p.setClipping(false);
        const QPointF at(r.left() + m_p->m_color.hsvSaturationF() * r.width(), r.top() + (1 - m_p->m_color.valueF()) * r.height());
        p.setPen(QPen(Qt::white, 2));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(at, 6, 6);
        p.setPen(QPen(QColor(0, 0, 0, 90), 1));
        p.drawEllipse(at, 7.5, 7.5);
    }
    void mousePressEvent(QMouseEvent* e) override { pick(e->position(), false); }
    void mouseMoveEvent(QMouseEvent* e) override { pick(e->position(), false); }
    void mouseReleaseEvent(QMouseEvent* e) override { pick(e->position(), true); }
private:
    void pick(QPointF pos, bool commit) {
        const QRectF r = rect().adjusted(1, 1, -1, -1);
        const double s = std::clamp((pos.x() - r.left()) / r.width(), 0.0, 1.0), v = std::clamp(1 - (pos.y() - r.top()) / r.height(), 0.0, 1.0);
        const float h = std::max(0.0f, m_p->m_color.hsvHueF());
        m_p->apply(QColor::fromHsvF(h, s, v, m_p->m_color.alphaF()), commit);
    }
    ColorPicker* m_p;
};

class HueBar : public QWidget {
public:
    explicit HueBar(ColorPicker* p) : QWidget(p), m_p(p) { setFixedHeight(14); setCursor(Qt::PointingHandCursor); }
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r = rect().adjusted(1, 2, -1, -2);
        QLinearGradient g(r.topLeft(), r.topRight());
        for (int i = 0; i <= 6; ++i) g.setColorAt(i / 6.0, QColor::fromHsvF(i / 6.0 >= 1 ? 0.9999 : i / 6.0, 1, 1));
        p.setBrush(g);
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(r, 5, 5);
        const double x = r.left() + std::max(0.0f, m_p->m_color.hsvHueF()) * r.width();
        p.setPen(QPen(Qt::white, 2));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(QPointF(x, r.center().y()), 6, 6);
    }
    void mousePressEvent(QMouseEvent* e) override { pick(e->position().x(), false); }
    void mouseMoveEvent(QMouseEvent* e) override { pick(e->position().x(), false); }
    void mouseReleaseEvent(QMouseEvent* e) override { pick(e->position().x(), true); }
private:
    void pick(double x, bool commit) {
        const double h = std::clamp((x - 1) / std::max(1, width() - 2), 0.0, 0.9999);
        const QColor c = m_p->m_color;
        m_p->apply(QColor::fromHsvF(h, std::max(c.hsvSaturationF(), c.saturationF() > 0 ? c.hsvSaturationF() : 0.0f), c.valueF(), c.alphaF()), commit);
    }
    ColorPicker* m_p;
};

class AlphaBar : public QWidget {
public:
    explicit AlphaBar(ColorPicker* p) : QWidget(p), m_p(p) { setFixedHeight(14); setCursor(Qt::PointingHandCursor); }
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRect r = rect().adjusted(1, 2, -1, -2);
        QPainterPath clip;
        clip.addRoundedRect(r, 5, 5);
        p.setClipPath(clip);
        drawChecker(p, r);
        QColor a = m_p->m_color, b = a;
        a.setAlpha(0);
        b.setAlpha(255);
        QLinearGradient g(r.topLeft(), r.topRight());
        g.setColorAt(0, a);
        g.setColorAt(1, b);
        p.fillRect(r, g);
        p.setClipping(false);
        const double x = r.left() + m_p->m_color.alphaF() * r.width();
        p.setPen(QPen(Qt::white, 2));
        p.drawEllipse(QPointF(x, r.center().y()), 6, 6);
    }
    void mousePressEvent(QMouseEvent* e) override { pick(e->position().x(), false); }
    void mouseMoveEvent(QMouseEvent* e) override { pick(e->position().x(), false); }
    void mouseReleaseEvent(QMouseEvent* e) override { pick(e->position().x(), true); }
private:
    void pick(double x, bool commit) {
        QColor c = m_p->m_color;
        c.setAlphaF(std::clamp((x - 1) / std::max(1, width() - 2), 0.0, 1.0));
        m_p->apply(c, commit);
    }
    ColorPicker* m_p;
};

QList<QColor> ColorPicker::studioPalette() {
    return {QColor("#FFFFFF"), QColor("#F3EEE7"), QColor("#E8DCCB"), QColor("#C9A46A"), QColor("#B08D57"), QColor("#D8B4A6"),
            QColor("#B5838D"), QColor("#7A2E3A"), QColor("#7D8F69"), QColor("#2F3E56"), QColor("#3A2E2A"), QColor("#1E1E1E")};
}

QList<QColor> ColorPicker::recentColors() {
    QList<QColor> out;
    for (const QString& s : QSettings().value("recentColors").toStringList()) out << QColor(s);
    return out;
}

void ColorPicker::pushRecent(const QColor& c) {
    QStringList l = QSettings().value("recentColors").toStringList();
    const QString n = c.name(QColor::HexArgb);
    l.removeAll(n);
    l.prepend(n);
    QSettings().setValue("recentColors", l.mid(0, 12));
}

static QToolButton* swatchButton(const QColor& c) {
    auto* b = new QToolButton;
    b->setFixedSize(22, 22);
    b->setToolTip(c.name(QColor::HexRgb).toUpper());
    b->setStyleSheet(QStringLiteral("QToolButton { background: %1; border: 1px solid #4A4C53; border-radius: 5px; }"
                                    "QToolButton:hover { border-color: #E3A35F; }").arg(c.name(QColor::HexArgb)));
    return b;
}

ColorPicker::ColorPicker(QWidget* parent) : QWidget(parent) {
    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(10, 10, 10, 10);
    lay->setSpacing(8);
    m_sv = new SvSquare(this);
    lay->addWidget(m_sv);
    auto* bars = new QHBoxLayout;
    auto* barCol = new QVBoxLayout;
    m_hue = new HueBar(this);
    m_alpha = new AlphaBar(this);
    barCol->addWidget(m_hue);
    barCol->addWidget(m_alpha);
    bars->addLayout(barCol, 1);
    auto* pipette = new QToolButton;
    pipette->setObjectName("eyedropper");
    pipette->setIcon(nicon("pipette"));
    pipette->setToolTip(QStringLiteral("Ống hút: bấm rồi bấm vào bất kỳ điểm nào trên màn hình để lấy màu"));
    connect(pipette, &QToolButton::clicked, this, &ColorPicker::startEyedropper);
    bars->addWidget(pipette);
    lay->addLayout(bars);

    auto* fields = new QHBoxLayout;
    m_preview = new QWidget;
    m_preview->setFixedSize(28, 28);
    m_hex = new QLineEdit;
    m_hex->setObjectName("hexEdit");
    m_hex->setMaxLength(9);
    m_hex->setFixedWidth(78);
    fields->addWidget(m_preview);
    fields->addWidget(new QLabel("#"));
    fields->addWidget(m_hex);
    auto spin = [&](const QString& label) {
        auto* s = new QSpinBox;
        s->setRange(0, 255);
        s->setFixedWidth(46);
        s->setToolTip(label);
        fields->addWidget(s);
        return s;
    };
    m_r = spin("R");
    m_g = spin("G");
    m_b = spin("B");
    m_a = spin(QStringLiteral("Độ trong (A)"));
    lay->addLayout(fields);
    connect(m_hex, &QLineEdit::editingFinished, this, [this] {
        bool ok = false;
        const QColor c = parseHexColor(m_hex->text(), &ok);
        if (ok) apply(c, true, true);
        else syncFields();
    });
    for (QSpinBox* s : {m_r, m_g, m_b, m_a})
        connect(s, &QSpinBox::editingFinished, this, [this] { apply(QColor(m_r->value(), m_g->value(), m_b->value(), m_a->value()), true, true); });

    auto* palTitle = new QLabel(QStringLiteral("MÀU STUDIO"));
    palTitle->setObjectName("sectionTitle");
    lay->addWidget(palTitle);
    auto* pal = new QGridLayout;
    pal->setSpacing(5);
    int i = 0;
    for (const QColor& c : studioPalette()) {
        auto* b = swatchButton(c);
        connect(b, &QToolButton::clicked, this, [this, c] { apply(c, true); });
        pal->addWidget(b, i / 8, i % 8);
        ++i;
    }
    lay->addLayout(pal);
    auto* recTitle = new QLabel(QStringLiteral("VỪA DÙNG"));
    recTitle->setObjectName("sectionTitle");
    lay->addWidget(recTitle);
    m_recentGrid = new QGridLayout;
    m_recentGrid->setSpacing(5);
    lay->addLayout(m_recentGrid);
    rebuildRecent();
    syncFields();
}

void ColorPicker::rebuildRecent() {
    while (QLayoutItem* it = m_recentGrid->takeAt(0)) {
        delete it->widget();
        delete it;
    }
    int i = 0;
    for (const QColor& c : recentColors()) {
        auto* b = swatchButton(c);
        connect(b, &QToolButton::clicked, this, [this, c] { apply(c, true); });
        m_recentGrid->addWidget(b, i / 8, i % 8);
        ++i;
    }
}

void ColorPicker::setColor(const QColor& c) {
    m_color = c.isValid() ? c : QColor(Qt::white);
    syncFields();
}

void ColorPicker::apply(const QColor& c, bool commit, bool fromFields) {
    m_color = c;
    if (!fromFields || commit) syncFields();
    emit colorChanged(c);
    if (commit) {
        pushRecent(c);
        rebuildRecent();
        emit colorCommitted(c);
    }
}

void ColorPicker::syncFields() {
    const QSignalBlocker b1(m_hex), b2(m_r), b3(m_g), b4(m_b), b5(m_a);
    m_hex->setText(m_color.alpha() == 255 ? m_color.name(QColor::HexRgb).mid(1).toUpper() : m_color.name(QColor::HexArgb).mid(1).toUpper());
    m_r->setValue(m_color.red());
    m_g->setValue(m_color.green());
    m_b->setValue(m_color.blue());
    m_a->setValue(m_color.alpha());
    m_preview->setStyleSheet(QStringLiteral("background: %1; border: 1px solid #4A4C53; border-radius: 6px;").arg(m_color.name(QColor::HexArgb)));
    m_sv->update();
    m_hue->update();
    m_alpha->update();
}

void ColorPicker::startEyedropper() {
    m_picking = true;
    qApp->installEventFilter(this);
    QApplication::setOverrideCursor(Qt::CrossCursor);
}

bool ColorPicker::eventFilter(QObject* o, QEvent* e) {
    if (m_picking && e->type() == QEvent::MouseButtonPress) {
        const QPoint g = static_cast<QMouseEvent*>(e)->globalPosition().toPoint();
        m_picking = false;
        qApp->removeEventFilter(this);
        QApplication::restoreOverrideCursor();
        if (QScreen* s = QGuiApplication::screenAt(g)) {
            const QPoint local = g - s->geometry().topLeft();
            const QImage px = s->grabWindow(0, local.x(), local.y(), 1, 1).toImage();
            if (!px.isNull()) apply(QColor(px.pixel(0, 0)), true);
        }
        return true;  // swallow the click that picked the colour
    }
    return QWidget::eventFilter(o, e);
}

ColorField::ColorField(const QString& name, QWidget* parent) : QWidget(parent) {
    setObjectName(name);
    auto* l = new QHBoxLayout(this);
    l->setContentsMargins(0, 0, 0, 0);
    l->setSpacing(6);
    m_swatch = new QToolButton;
    m_swatch->setObjectName(name + "Swatch");
    m_swatch->setFixedSize(30, 26);
    m_swatch->setToolTip(QStringLiteral("Mở bảng màu"));
    m_hex = new QLineEdit;
    m_hex->setObjectName(name + "Hex");
    m_hex->setMaxLength(9);
    m_hex->setPlaceholderText("#FFFFFF");
    l->addWidget(m_swatch);
    l->addWidget(m_hex, 1);
    connect(m_hex, &QLineEdit::editingFinished, this, [this] {
        bool ok = false;
        const QColor c = parseHexColor(m_hex->text(), &ok);
        if (!ok || c == m_color) {
            setColor(m_color);
            return;
        }
        m_color = c;
        paintSwatch();
        ColorPicker::pushRecent(c);
        emit colorEdited(c, true);
    });
    connect(m_swatch, &QToolButton::clicked, this, [this] {
        if (!m_popup) {
            m_popup = new QWidget(this, Qt::Popup);
            m_popup->setObjectName("panel");
            m_popup->setAttribute(Qt::WA_StyledBackground);
            m_popup->setStyleSheet(QStringLiteral("QWidget#panel { background: %1; border: 1px solid %2; border-radius: 10px; }")
                                       .arg(theme::bg1.name(), theme::border.name()));
            auto* pl = new QVBoxLayout(m_popup);
            pl->setContentsMargins(0, 0, 0, 0);
            m_picker = new ColorPicker;
            pl->addWidget(m_picker);
            connect(m_picker, &ColorPicker::colorChanged, this, [this](const QColor& c) {
                m_color = c;
                paintSwatch();
                emit colorEdited(c, false);
            });
            connect(m_picker, &ColorPicker::colorCommitted, this, [this](const QColor& c) {
                m_color = c;
                paintSwatch();
                emit colorEdited(c, true);
            });
        }
        m_picker->setColor(m_color);
        m_popup->adjustSize();
        QPoint at = m_swatch->mapToGlobal(QPoint(0, m_swatch->height() + 4));
        if (QScreen* s = QGuiApplication::screenAt(at)) {
            const QRect g = s->availableGeometry();
            at.setX(std::min(at.x(), g.right() - m_popup->width()));
            at.setY(std::min(at.y(), g.bottom() - m_popup->height()));
        }
        m_popup->move(at);
        m_popup->show();
    });
    setColor(Qt::white);
}

void ColorField::setColor(const QColor& c) {
    m_color = c;
    paintSwatch();
    const QSignalBlocker b(m_hex);
    m_hex->setText(c.alpha() == 255 ? c.name(QColor::HexRgb).toUpper() : c.name(QColor::HexArgb).toUpper());
}

void ColorField::paintSwatch() {
    m_swatch->setStyleSheet(QStringLiteral("QToolButton { background: %1; border: 1px solid #4A4C53; border-radius: 6px; }"
                                           "QToolButton:hover { border-color: #E3A35F; }").arg(m_color.name(QColor::HexArgb)));
    const QSignalBlocker b(m_hex);
    m_hex->setText(m_color.alpha() == 255 ? m_color.name(QColor::HexRgb).toUpper() : m_color.name(QColor::HexArgb).toUpper());
}

}  // namespace ni
