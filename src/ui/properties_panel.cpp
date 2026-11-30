#include "properties_panel.h"
#include "paths.h"
#include <QCheckBox>
#include <QEvent>
#include <QColorDialog>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>
#include "crop.h"
#include "font_picker.h"
#include "text_vars.h"

namespace ni {

namespace {
const QList<QColor> kSwatches{QColor("#3A2E2A"), QColor("#B08D57"), QColor("#C9A96E"), QColor("#B5838D"),
                              QColor("#7D8F69"), QColor("#2F3E56"), QColor("#7A2E3A"), QColor("#FFFFFF")};
enum Field { FX, FY, FW, FH, FRot, FOpacity, FText, FSize, FSpacing, FLineH, FShadowBlur, FOutlineW, FRadius, FBorder, FStyle };
}  // namespace

PropertiesPanel::PropertiesPanel(DocumentModel* model, FontLibrary* fonts, ImageProvider* prov, QWidget* parent)
    : QScrollArea(parent), m_fonts(fonts), m_prov(prov) {
    setWidgetResizable(true);
    setMinimumWidth(300);
    auto* root = new QWidget;
    auto* lay = new QVBoxLayout(root);
    m_hint = new QLabel;
    m_hint->setWordWrap(true);
    lay->addWidget(m_hint);

    // --- geometry
    m_geomBox = new QGroupBox(QStringLiteral("Vị trí & kích thước"));
    auto* g = new QGridLayout(m_geomBox);
    m_x = spin("xSpin", -2000, 4000, 0.5, 1, " mm");
    m_y = spin("ySpin", -2000, 4000, 0.5, 1, " mm");
    m_w = spin("wSpin", 1, 4000, 0.5, 1, " mm");
    m_h = spin("hSpin", 1, 4000, 0.5, 1, " mm");
    m_rot = spin("rotSpin", -360, 360, 1, 1, "°");
    m_opacity = spin("opacitySpin", 0, 100, 5, 0, " %");
    g->addWidget(new QLabel("X"), 0, 0); g->addWidget(m_x, 0, 1); g->addWidget(new QLabel("Y"), 0, 2); g->addWidget(m_y, 0, 3);
    g->addWidget(new QLabel(QStringLiteral("Rộng")), 1, 0); g->addWidget(m_w, 1, 1); g->addWidget(new QLabel(QStringLiteral("Cao")), 1, 2); g->addWidget(m_h, 1, 3);
    g->addWidget(new QLabel(QStringLiteral("Xoay")), 2, 0); g->addWidget(m_rot, 2, 1); g->addWidget(new QLabel(QStringLiteral("Độ đậm")), 2, 2); g->addWidget(m_opacity, 2, 3);
    m_lock = new QCheckBox(QStringLiteral("Khóa"));
    m_hide = new QCheckBox(QStringLiteral("Ẩn"));
    g->addWidget(m_lock, 3, 0, 1, 2);
    g->addWidget(m_hide, 3, 2, 1, 2);
    auto* layers = new QHBoxLayout;
    const QList<QPair<QString, int>> layerBtns{{QStringLiteral("Lên trên cùng"), 100000}, {QStringLiteral("Lên"), 1}, {QStringLiteral("Xuống"), -1}, {QStringLiteral("Xuống dưới cùng"), -100000}};
    for (const auto& [label, delta] : layerBtns) {
        auto* b = new QPushButton(label);
        b->setToolTip(QStringLiteral("Thứ tự lớp"));
        connect(b, &QPushButton::clicked, this, [this, d = delta] { for (const auto& id : m_ids) reorder(*m_model, m_page, id, d); });
        layers->addWidget(b);
    }
    g->addLayout(layers, 4, 0, 1, 4);
    lay->addWidget(m_geomBox);

    auto geom = [this](int field, const std::function<void(Element&, double)>& fn, QDoubleSpinBox* sb) {
        connect(sb, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this, field, fn](double v) {
            if (!m_updating) editCurrent(field, [&](Element& e) { fn(e, v); }, QStringLiteral("Sửa thông số"));
        });
    };
    geom(FX, [](Element& e, double v) { e.rectMm.moveLeft(v); }, m_x);
    geom(FY, [](Element& e, double v) { e.rectMm.moveTop(v); }, m_y);
    geom(FW, [](Element& e, double v) { e.rectMm.setWidth(v); }, m_w);
    geom(FH, [](Element& e, double v) { e.rectMm.setHeight(v); }, m_h);
    geom(FRot, [](Element& e, double v) { e.rotationDeg = v; }, m_rot);
    geom(FOpacity, [](Element& e, double v) { e.opacity = v / 100.0; }, m_opacity);
    connect(m_lock, &QCheckBox::toggled, this, [this](bool v) { if (!m_updating) setLocked(*m_model, m_page, m_ids, v); });
    connect(m_hide, &QCheckBox::toggled, this, [this](bool v) { if (!m_updating) ni::setHidden(*m_model, m_page, m_ids, v); });

    // --- text
    m_textBox = new QGroupBox(QStringLiteral("Chữ"));
    auto* tf = new QFormLayout(m_textBox);
    m_text = new QPlainTextEdit;
    m_text->setObjectName("textEdit");
    m_text->setMaximumHeight(80);
    m_text->setPlaceholderText(QStringLiteral("Dùng {{bride}}, {{groom}}, {{date}}, {{venue}} để tự điền thông tin cặp đôi"));
    tf->addRow(m_text);
    m_fontBtn = new QPushButton;
    tf->addRow(QStringLiteral("Font"), m_fontBtn);
    m_size = spin("sizeSpin", 2, 600, 1, 1, " pt");
    tf->addRow(QStringLiteral("Cỡ chữ"), m_size);
    m_color = colorButton("textColor");
    auto* colorRow = new QHBoxLayout;
    colorRow->addWidget(m_color);
    for (const QColor& c : kSwatches) {
        auto* sw = new QPushButton;
        sw->setFixedSize(18, 18);
        sw->setStyleSheet(QString("background:%1; border:1px solid #999;").arg(c.name()));
        connect(sw, &QPushButton::clicked, this, [this, c] {
            editCurrent(FStyle, [&](Element& e) { if (auto* t = std::get_if<TextElement>(&e.data)) t->style.color = c; }, QStringLiteral("Màu chữ"));
        });
        colorRow->addWidget(sw);
    }
    tf->addRow(QStringLiteral("Màu"), colorRow);
    m_spacing = spin("spacingSpin", -50, 300, 5, 0, " %");
    m_lineH = spin("lineSpin", 0.5, 4, 0.05, 2, "");
    tf->addRow(QStringLiteral("Giãn chữ"), m_spacing);
    tf->addRow(QStringLiteral("Giãn dòng"), m_lineH);
    m_align = new QComboBox;
    m_align->addItems({QStringLiteral("Căn trái"), QStringLiteral("Căn giữa"), QStringLiteral("Căn phải")});
    tf->addRow(QStringLiteral("Căn lề"), m_align);
    m_upper = new QCheckBox(QStringLiteral("IN HOA"));
    m_fit = new QCheckBox(QStringLiteral("Tự co chữ vừa khung"));
    tf->addRow(m_upper);
    tf->addRow(m_fit);
    m_shadow = new QCheckBox(QStringLiteral("Bóng chữ"));
    m_shadowColor = colorButton("shadowColor");
    m_shadowBlur = spin("shadowBlurSpin", 0, 20, 0.5, 1, " mm");
    auto* shRow = new QHBoxLayout;
    shRow->addWidget(m_shadow); shRow->addWidget(m_shadowColor); shRow->addWidget(m_shadowBlur);
    tf->addRow(shRow);
    m_outline = new QCheckBox(QStringLiteral("Viền chữ"));
    m_outlineColor = colorButton("outlineColor");
    m_outlineW = spin("outlineSpin", 0.05, 5, 0.05, 2, " mm");
    auto* olRow = new QHBoxLayout;
    olRow->addWidget(m_outline); olRow->addWidget(m_outlineColor); olRow->addWidget(m_outlineW);
    tf->addRow(olRow);
    lay->addWidget(m_textBox);

    m_pickerPopup = new QWidget(this, Qt::Popup);
    auto* pl = new QVBoxLayout(m_pickerPopup);
    m_picker = new FontPicker(m_fonts);
    pl->addWidget(m_picker);
    m_pickerPopup->resize(380, 460);
    connect(m_fontBtn, &QPushButton::clicked, this, [this] {
        m_pickerPopup->move(m_fontBtn->mapToGlobal(QPoint(0, m_fontBtn->height())));
        m_pickerPopup->show();
    });
    connect(m_picker, &FontPicker::fontChosen, this, [this](const QString& fam) {
        editCurrent(FStyle, [&](Element& e) { if (auto* t = std::get_if<TextElement>(&e.data)) { t->style.family = fam; t->style.styleName.clear(); } }, QStringLiteral("Đổi font"));
        m_pickerPopup->hide();
    });
    m_text->installEventFilter(this);
    connect(m_text, &QPlainTextEdit::textChanged, this, [this] {
        if (m_updating) return;
        // While typing only compose to NFC; trailing spaces are trimmed when the box loses focus.
        const QString v = m_text->toPlainText().normalized(QString::NormalizationForm_C);
        editCurrent(FText, [&](Element& e) { if (auto* t = std::get_if<TextElement>(&e.data)) t->text = v; }, QStringLiteral("Sửa chữ"));
    });
    auto styleSpin = [this](int field, QDoubleSpinBox* sb, const std::function<void(TextStyle&, double)>& fn) {
        connect(sb, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this, field, fn](double v) {
            if (!m_updating) editCurrent(field, [&](Element& e) { if (auto* t = std::get_if<TextElement>(&e.data)) fn(t->style, v); }, QStringLiteral("Kiểu chữ"));
        });
    };
    styleSpin(FSize, m_size, [](TextStyle& s, double v) { s.sizePt = v; });
    styleSpin(FSpacing, m_spacing, [](TextStyle& s, double v) { s.letterSpacingPct = v; });
    styleSpin(FLineH, m_lineH, [](TextStyle& s, double v) { s.lineHeight = v; });
    styleSpin(FShadowBlur, m_shadowBlur, [](TextStyle& s, double v) { s.shadowBlurMm = v; });
    styleSpin(FOutlineW, m_outlineW, [](TextStyle& s, double v) { s.outlineWidthMm = v; });
    auto styleCheck = [this](QCheckBox* cb, const std::function<void(TextStyle&, bool)>& fn) {
        connect(cb, &QCheckBox::toggled, this, [this, fn](bool v) {
            if (!m_updating) editCurrent(FStyle, [&](Element& e) { if (auto* t = std::get_if<TextElement>(&e.data)) fn(t->style, v); }, QStringLiteral("Kiểu chữ"));
        });
    };
    styleCheck(m_upper, [](TextStyle& s, bool v) { s.uppercase = v; });
    styleCheck(m_fit, [](TextStyle& s, bool v) { s.fitToBox = v; });
    styleCheck(m_shadow, [](TextStyle& s, bool v) { s.shadow = v; });
    styleCheck(m_outline, [](TextStyle& s, bool v) { s.outline = v; });
    connect(m_align, qOverload<int>(&QComboBox::activated), this, [this](int i) {
        const Qt::Alignment a = i == 0 ? Qt::AlignLeft : i == 2 ? Qt::AlignRight : Qt::AlignHCenter;
        editCurrent(FStyle, [&](Element& e) { if (auto* t = std::get_if<TextElement>(&e.data)) t->style.align = a; }, QStringLiteral("Căn lề"));
    });
    auto styleColor = [this](QPushButton* b, const std::function<QColor&(TextStyle&)>& field) {
        connect(b, &QPushButton::clicked, this, [this, field] {
            const Element* e = current();
            const auto* t = e ? std::get_if<TextElement>(&e->data) : nullptr;
            if (!t) return;
            TextStyle copy = t->style;
            const QColor c = QColorDialog::getColor(field(copy), this, QStringLiteral("Chọn màu"), QColorDialog::ShowAlphaChannel);
            if (!c.isValid()) return;
            editCurrent(FStyle, [&](Element& el) { if (auto* tt = std::get_if<TextElement>(&el.data)) field(tt->style) = c; }, QStringLiteral("Màu"));
        });
    };
    styleColor(m_color, [](TextStyle& s) -> QColor& { return s.color; });
    styleColor(m_shadowColor, [](TextStyle& s) -> QColor& { return s.shadowColor; });
    styleColor(m_outlineColor, [](TextStyle& s) -> QColor& { return s.outlineColor; });

    // --- image
    m_imageBox = new QGroupBox(QStringLiteral("Ảnh"));
    auto* imf = new QFormLayout(m_imageBox);
    m_radius = spin("radiusSpin", 0, 500, 0.5, 1, " mm");
    m_border = spin("borderSpin", 0, 100, 0.5, 1, " mm");
    m_borderColor = colorButton("borderColor");
    imf->addRow(QStringLiteral("Bo góc"), m_radius);
    imf->addRow(QStringLiteral("Viền"), m_border);
    imf->addRow(QStringLiteral("Màu viền"), m_borderColor);
    auto* cropBtn = new QPushButton(QStringLiteral("Cắt ảnh…"));
    auto* replaceBtn = new QPushButton(QStringLiteral("Thay ảnh…"));
    auto* refitBtn = new QPushButton(QStringLiteral("Vừa khung lại"));
    imf->addRow(cropBtn);
    imf->addRow(replaceBtn);
    imf->addRow(refitBtn);
    auto* cropHint = new QLabel(QStringLiteral("Nhấp đúp vào ảnh để kéo/phóng trong khung. Ctrl + kéo ảnh sang khung khác để đổi chỗ."));
    cropHint->setWordWrap(true);
    cropHint->setStyleSheet("color: gray; font-size: 11px;");
    imf->addRow(cropHint);
    lay->addWidget(m_imageBox);
    auto imgSpin = [this](int field, QDoubleSpinBox* sb, bool radius) {
        connect(sb, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this, field, radius](double v) {
            if (!m_updating) editCurrent(field, [&](Element& e) { if (auto* im = std::get_if<ImageElement>(&e.data)) (radius ? im->cornerRadiusMm : im->borderMm) = v; }, QStringLiteral("Kiểu khung ảnh"));
        });
    };
    imgSpin(FRadius, m_radius, true);
    imgSpin(FBorder, m_border, false);
    connect(m_borderColor, &QPushButton::clicked, this, [this] {
        const QColor c = QColorDialog::getColor(Qt::white, this, QStringLiteral("Màu viền"));
        if (c.isValid()) editCurrent(FStyle, [&](Element& e) { if (auto* im = std::get_if<ImageElement>(&e.data)) im->borderColor = c; }, QStringLiteral("Màu viền"));
    });
    connect(cropBtn, &QPushButton::clicked, this, [this] { if (!m_ids.isEmpty()) emit requestCropTool(m_ids.first()); });
    connect(replaceBtn, &QPushButton::clicked, this, [this] { if (!m_ids.isEmpty()) emit requestReplaceImage(m_ids.first()); });
    connect(refitBtn, &QPushButton::clicked, this, [this] {
        const Element* e = current();
        const auto* im = e ? std::get_if<ImageElement>(&e->data) : nullptr;
        if (!im || im->path.isEmpty()) return;
        const ImageInfo inf = m_prov->info(im->path);
        if (inf.exists) setCrop(*m_model, m_page, e->id, autoFill(inf.sizePx, e->rectMm.size(), QPointF(0.5, 0.4)), -1);
    });

    // --- decoration
    m_decoBox = new QGroupBox(QStringLiteral("Họa tiết"));
    auto* df = new QFormLayout(m_decoBox);
    m_tint = colorButton("tintColor");
    df->addRow(QStringLiteral("Màu"), m_tint);
    lay->addWidget(m_decoBox);
    connect(m_tint, &QPushButton::clicked, this, [this] {
        const QColor c = QColorDialog::getColor(QColor("#B08D57"), this, QStringLiteral("Màu họa tiết"));
        if (c.isValid() && !m_ids.isEmpty()) setDecorationTint(*m_model, m_page, m_ids.first(), c);
    });

    // --- page background
    m_pageBox = new QGroupBox(QStringLiteral("Nền trang"));
    auto* pf = new QFormLayout(m_pageBox);
    m_bgColor = colorButton("bgColor");
    pf->addRow(QStringLiteral("Màu nền"), m_bgColor);
    m_texture = new QComboBox;
    m_texture->addItem(QStringLiteral("(Không)"), QString());
    QFile tf2(ni::assetsDir() + "/textures/index.json");
    if (tf2.open(QIODevice::ReadOnly))
        for (const auto& v : QJsonDocument::fromJson(tf2.readAll()).array()) m_texture->addItem(v.toObject()["label"].toString(), v.toObject()["id"].toString());
    pf->addRow(QStringLiteral("Giấy nền"), m_texture);
    auto* blurBtn = new QPushButton(QStringLiteral("Nền ảnh mờ từ ảnh…"));
    pf->addRow(blurBtn);
    lay->addWidget(m_pageBox);
    connect(m_bgColor, &QPushButton::clicked, this, [this] {
        const QColor c = QColorDialog::getColor(Qt::white, this, QStringLiteral("Màu nền"));
        if (!c.isValid()) return;
        Background b;
        b.kind = Background::Color;
        b.color = c;
        setBackground(*m_model, m_page, b);
    });
    connect(m_texture, qOverload<int>(&QComboBox::activated), this, [this](int i) {
        Background b = m_model->doc().pages[m_page].background;
        const QString id = m_texture->itemData(i).toString();
        b.kind = id.isEmpty() ? Background::Color : Background::Texture;
        b.textureId = id;
        setBackground(*m_model, m_page, b);
    });
    connect(blurBtn, &QPushButton::clicked, this, &PropertiesPanel::requestBlurredBackground);

    lay->addStretch(1);
    setWidget(root);
    setModel(model);
}

QDoubleSpinBox* PropertiesPanel::spin(const QString& name, double min, double max, double step, int decimals, const QString& suffix) {
    auto* s = new QDoubleSpinBox;
    s->setObjectName(name);
    s->setRange(min, max);
    s->setSingleStep(step);
    s->setDecimals(decimals);
    s->setSuffix(suffix);
    s->setKeyboardTracking(false);
    return s;
}

QPushButton* PropertiesPanel::colorButton(const QString& name) {
    auto* b = new QPushButton;
    b->setObjectName(name);
    b->setFixedSize(36, 22);
    return b;
}

void PropertiesPanel::setButtonColor(QPushButton* b, const QColor& c) {
    b->setStyleSheet(QString("background:%1; border:1px solid #888;").arg(c.isValid() ? c.name(QColor::HexArgb) : "transparent"));
}

void PropertiesPanel::setModel(DocumentModel* m) {
    if (m_model) disconnect(m_model, nullptr, this, nullptr);
    m_model = m;
    m_ids.clear();
    if (m_model) {
        connect(m_model, &DocumentModel::pageChanged, this, [this](int p) { if (p == m_page) refresh(); });
        connect(m_model, &DocumentModel::documentChanged, this, &PropertiesPanel::refresh);
    }
    refresh();
}

void PropertiesPanel::setSelection(int page, const QStringList& ids) {
    m_page = page;
    m_ids = ids;
    ++m_session;
    m_lastField = -1;
    refresh();
}

bool PropertiesPanel::eventFilter(QObject* obj, QEvent* ev) {
    if (obj == m_text && ev->type() == QEvent::FocusOut) {
        const Element* e = current();
        const auto* t = e ? std::get_if<TextElement>(&e->data) : nullptr;
        const QString clean = normalizeInput(m_text->toPlainText());
        if (t && clean != t->text) editCurrent(FText, [&](Element& el) { if (auto* tt = std::get_if<TextElement>(&el.data)) tt->text = clean; }, QStringLiteral("Sửa chữ"));
    }
    return QScrollArea::eventFilter(obj, ev);
}

const Element* PropertiesPanel::current() const {
    if (!m_model || m_ids.isEmpty() || m_page >= m_model->doc().pages.size()) return nullptr;
    for (const auto& e : m_model->doc().pages[m_page].elements)
        if (e.id == m_ids.first()) return &e;
    return nullptr;
}

int PropertiesPanel::key(int field) {
    if (field != m_lastField) {
        ++m_session;
        m_lastField = field;
    }
    return 50000 + (m_session % 10000) * 20 + field;
}

void PropertiesPanel::editCurrent(int field, const std::function<void(Element&)>& fn, const QString& label) {
    if (!m_model || m_ids.isEmpty()) return;
    const QStringList ids = m_ids;
    m_model->editPage(m_page, [&](Page& p) {
        for (auto& e : p.elements)
            if (ids.contains(e.id) && (!e.locked || field == FText || field >= FSize)) fn(e);
    }, label, field == FStyle ? -1 : key(field));
}

void PropertiesPanel::refresh() {
    m_updating = true;
    const Element* e = current();
    const bool any = e != nullptr;
    m_geomBox->setVisible(any);
    m_textBox->setVisible(any && e->kind == ElementKind::Text);
    m_imageBox->setVisible(any && e->kind == ElementKind::Image);
    m_decoBox->setVisible(any && e->kind == ElementKind::Decoration);
    m_pageBox->setVisible(!any && m_model && m_page < m_model->doc().pages.size());
    m_hint->setText(any ? (m_ids.size() > 1 ? QStringLiteral("Đang chọn %1 đối tượng").arg(m_ids.size()) : QString())
                        : QStringLiteral("Chọn chữ, ảnh hoặc họa tiết trên trang để chỉnh. Khi không chọn gì, bạn chỉnh được nền trang."));
    if (any) {
        m_x->setValue(e->rectMm.x()); m_y->setValue(e->rectMm.y());
        m_w->setValue(e->rectMm.width()); m_h->setValue(e->rectMm.height());
        m_rot->setValue(e->rotationDeg); m_opacity->setValue(e->opacity * 100);
        m_lock->setChecked(e->locked); m_hide->setChecked(e->hidden);
        if (auto* t = std::get_if<TextElement>(&e->data)) {
            if (m_text->toPlainText().normalized(QString::NormalizationForm_C) != t->text) m_text->setPlainText(t->text);
            m_fontBtn->setText(t->style.family.isEmpty() ? QStringLiteral("(Mặc định)") : t->style.family);
            QFont f(t->style.family);
            f.setPointSize(13);
            m_fontBtn->setFont(f);
            m_picker->setCurrentFamily(t->style.family);
            m_size->setValue(t->style.sizePt);
            setButtonColor(m_color, t->style.color);
            m_spacing->setValue(t->style.letterSpacingPct);
            m_lineH->setValue(t->style.lineHeight);
            m_align->setCurrentIndex((t->style.align & Qt::AlignLeft) ? 0 : (t->style.align & Qt::AlignRight) ? 2 : 1);
            m_upper->setChecked(t->style.uppercase);
            m_fit->setChecked(t->style.fitToBox);
            m_shadow->setChecked(t->style.shadow);
            setButtonColor(m_shadowColor, t->style.shadowColor);
            m_shadowBlur->setValue(t->style.shadowBlurMm);
            m_outline->setChecked(t->style.outline);
            setButtonColor(m_outlineColor, t->style.outlineColor);
            m_outlineW->setValue(t->style.outlineWidthMm);
        } else if (auto* im = std::get_if<ImageElement>(&e->data)) {
            m_radius->setValue(im->cornerRadiusMm);
            m_border->setValue(im->borderMm);
            setButtonColor(m_borderColor, im->borderColor);
        } else if (auto* d = std::get_if<DecorationElement>(&e->data)) {
            setButtonColor(m_tint, d->tint);
        }
    } else if (m_model && m_page < m_model->doc().pages.size()) {
        const Background& b = m_model->doc().pages[m_page].background;
        setButtonColor(m_bgColor, b.color);
        m_texture->setCurrentIndex(std::max(0, m_texture->findData(b.kind == Background::Texture ? b.textureId : QString())));
    }
    m_updating = false;
}

}  // namespace ni
