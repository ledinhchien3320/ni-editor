#include "floating_text_bar.h"
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QPushButton>
#include <QScrollBar>
#include <QToolButton>
#include <QVBoxLayout>
#include "canvas_view.h"
#include "color_picker.h"
#include "font_picker.h"
#include "theme.h"

namespace ni {

FloatingTextBar::FloatingTextBar(CanvasView* view, const FontLibrary* fonts) : QFrame(view->viewport()), m_view(view) {
    setObjectName("floatingBar");
    setAttribute(Qt::WA_StyledBackground);
    setStyleSheet(QStringLiteral("QFrame#floatingBar { background: %1; border: 1px solid %2; border-radius: 10px; }")
                      .arg(theme::bg1.name(), theme::border.name()));
    auto* l = new QHBoxLayout(this);
    l->setContentsMargins(6, 4, 6, 4);
    l->setSpacing(4);
    m_font = new QPushButton;
    m_font->setObjectName("barFont");
    m_font->setFixedWidth(150);
    m_font->setToolTip(QStringLiteral("Font"));
    auto tool = [&](const QString& icon, const QString& tip, const QString& name, bool checkable = false) {
        auto* b = new QToolButton;
        b->setObjectName(name);
        b->setIcon(nicon(icon));
        b->setIconSize(QSize(16, 16));
        b->setToolTip(tip);
        b->setCheckable(checkable);
        return b;
    };
    auto* down = tool("zoom-out", QStringLiteral("Nhỏ hơn"), "sizeDown");
    m_size = new QDoubleSpinBox;
    m_size->setObjectName("barSize");
    m_size->setRange(1, 2000);
    m_size->setDecimals(0);
    m_size->setButtonSymbols(QAbstractSpinBox::NoButtons);
    m_size->setFixedWidth(52);
    m_size->setKeyboardTracking(false);
    auto* up = tool("zoom-in", QStringLiteral("Lớn hơn"), "sizeUp");
    m_color = new ColorField("barColor");
    m_color->setFixedWidth(118);
    m_align = tool("text-align-center", QStringLiteral("Căn lề (bấm để đổi)"), "barAlign");
    m_upper = tool("case-upper", QStringLiteral("IN HOA"), "barUpper", true);
    l->addWidget(m_font);
    l->addWidget(down);
    l->addWidget(m_size);
    l->addWidget(up);
    l->addWidget(m_color);
    l->addWidget(m_align);
    l->addWidget(m_upper);

    m_popup = new QWidget(this, Qt::Popup);
    m_popup->setObjectName("panel");
    m_popup->setAttribute(Qt::WA_StyledBackground);
    auto* pl = new QVBoxLayout(m_popup);
    m_picker = new FontPicker(const_cast<FontLibrary*>(fonts));
    pl->addWidget(m_picker);
    m_popup->resize(400, 520);
    connect(m_font, &QPushButton::clicked, this, [this] {
        m_popup->move(m_font->mapToGlobal(QPoint(0, m_font->height() + 4)));
        m_popup->show();
    });
    connect(m_picker, &FontPicker::fontChosen, this, [this](const QString& fam) {
        editStyle([&](TextStyle& s) { s.family = fam; s.styleName.clear(); }, QStringLiteral("Đổi font"));
        m_popup->hide();
    });
    auto step = [this](double k) {
        const TextElement* t = firstText();
        if (!t) return;
        setTextSizes(*m_model, m_view->page(), textIds(), std::max(1.0, std::round(t->style.sizePt * k)), -1);
    };
    connect(up, &QToolButton::clicked, this, [step] { step(1.1); });
    connect(down, &QToolButton::clicked, this, [step] { step(1 / 1.1); });
    connect(m_size, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this](double v) {
        if (!m_updating) setTextSizes(*m_model, m_view->page(), textIds(), v, -1);
    });
    connect(m_color, &ColorField::colorEdited, this, [this](const QColor& c, bool final) {
        if (m_updating) return;
        editStyle([&](TextStyle& s) { s.color = c; }, QStringLiteral("Màu chữ"), m_key);
        if (final) ++m_key;
    });
    connect(m_align, &QToolButton::clicked, this, [this] {
        const TextElement* t = firstText();
        if (!t) return;
        const Qt::Alignment a = (t->style.align & Qt::AlignLeft) ? Qt::AlignHCenter : (t->style.align & Qt::AlignRight) ? Qt::AlignLeft : Qt::AlignRight;
        editStyle([&](TextStyle& s) { s.align = a; }, QStringLiteral("Căn lề"));
    });
    connect(m_upper, &QToolButton::toggled, this, [this](bool v) {
        if (!m_updating) editStyle([&](TextStyle& s) { s.uppercase = v; }, QStringLiteral("IN HOA"));
    });

    connect(view, &CanvasView::selectionChanged, this, &FloatingTextBar::sync);
    connect(view, &CanvasView::zoomChanged, this, &FloatingTextBar::reposition);
    connect(view->horizontalScrollBar(), &QScrollBar::valueChanged, this, &FloatingTextBar::reposition);
    connect(view->verticalScrollBar(), &QScrollBar::valueChanged, this, &FloatingTextBar::reposition);
    hide();
}

void FloatingTextBar::setModel(DocumentModel* m) {
    if (m_model) disconnect(m_model, nullptr, this, nullptr);
    m_model = m;
    if (m_model) connect(m_model, &DocumentModel::pageChanged, this, [this] { sync(); });
    sync();
}

QStringList FloatingTextBar::textIds() const {
    QStringList out;
    if (!m_model || m_view->page() >= m_model->doc().pages.size()) return out;
    const QStringList sel = m_view->selectedIds();
    for (const auto& e : m_model->doc().pages[m_view->page()].elements)
        if (sel.contains(e.id) && e.kind == ElementKind::Text && !e.locked) out << e.id;
    return out;
}

const TextElement* FloatingTextBar::firstText() const {
    const QStringList ids = textIds();
    if (ids.isEmpty()) return nullptr;
    for (const auto& e : m_model->doc().pages[m_view->page()].elements)
        if (e.id == ids.first()) return std::get_if<TextElement>(&e.data);
    return nullptr;
}

void FloatingTextBar::editStyle(const std::function<void(TextStyle&)>& fn, const QString& label, int mergeKey) {
    const QStringList ids = textIds();
    if (ids.isEmpty()) return;
    m_model->editPage(m_view->page(), [&](Page& p) {
        for (auto& e : p.elements)
            if (ids.contains(e.id))
                if (auto* t = std::get_if<TextElement>(&e.data)) fn(t->style);
    }, label, mergeKey);
}

void FloatingTextBar::sync() {
    const TextElement* t = (m_model && !m_view->cropMode()) ? firstText() : nullptr;
    if (!t) {
        hide();
        return;
    }
    m_updating = true;
    m_font->setText(t->style.family.isEmpty() ? QStringLiteral("Font") : t->style.family);
    QFont f(t->style.family);
    f.setPixelSize(14);
    m_font->setFont(f);
    m_picker->setCurrentFamily(t->style.family);
    m_size->setValue(t->style.sizePt);
    m_color->setColor(t->style.color);
    m_upper->setChecked(t->style.uppercase);
    m_align->setIcon(nicon((t->style.align & Qt::AlignLeft) ? "text-align-start" : (t->style.align & Qt::AlignRight) ? "text-align-end" : "text-align-center"));
    m_updating = false;
    adjustSize();
    show();
    raise();
    reposition();
}

void FloatingTextBar::reposition() {
    if (!isVisible()) return;
    const QRect sel = m_view->selectionViewportRect();
    if (sel.isNull()) return;
    const QSize vp = m_view->viewport()->size();
    int x = sel.center().x() - width() / 2;
    x = std::clamp(x, 8, std::max(8, vp.width() - width() - 8));
    int y = sel.top() - height() - 44;  // clear of the rotate handle above the box
    if (y < 8) y = sel.bottom() + 14;   // no room above: go below
    y = std::clamp(y, 8, std::max(8, vp.height() - height() - 8));
    move(x, y);
}

}  // namespace ni
