#include "properties_panel.h"
#include "paths.h"
#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QEvent>
#include <QFile>
#include <QFontDatabase>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSlider>
#include <QToolButton>
#include <QVBoxLayout>
#include "color_picker.h"
#include "crop.h"
#include "font_picker.h"
#include "text_vars.h"
#include "theme.h"

namespace ni {

namespace {
enum Field { FX, FY, FW, FH, FRot, FOpacity, FText, FSize, FSpacing, FLineH, FShadowBlur, FOutlineW, FRadius, FBorder, FStyle,
             FColor, FShadowColor, FOutlineColor, FShadowDx, FShadowDy, FGroupX, FGroupY, FGroupScale };

// Dragging a field's label left/right changes its value, like Figma.
class ScrubLabel : public QLabel {
public:
    ScrubLabel(const QString& text, QDoubleSpinBox* target) : QLabel(text), m_t(target) {
        setCursor(Qt::SizeHorCursor);
        setObjectName("muted");
        setMinimumWidth(52);
        setToolTip(QStringLiteral("Kéo sang trái/phải để chỉnh nhanh (giữ Shift để chỉnh mạnh)"));
    }
protected:
    void mousePressEvent(QMouseEvent* e) override { m_last = e->globalPosition().x(); }
    void mouseMoveEvent(QMouseEvent* e) override {
        const double dx = e->globalPosition().x() - m_last;
        m_last = e->globalPosition().x();
        const double k = (e->modifiers() & Qt::ShiftModifier) ? 10 : 1;
        m_t->setValue(m_t->value() + dx * m_t->singleStep() * k);
    }
private:
    QDoubleSpinBox* m_t;
    double m_last = 0;
};

QToolButton* iconButton(const QString& icon, const QString& tip, bool checkable = false, const QString& name = {}) {
    auto* b = new QToolButton;
    b->setIcon(nicon(icon));
    b->setIconSize(QSize(17, 17));
    b->setToolTip(tip);
    b->setCheckable(checkable);
    if (!name.isEmpty()) b->setObjectName(name);
    return b;
}
}  // namespace

PropertiesPanel::PropertiesPanel(DocumentModel* model, FontLibrary* fonts, ImageProvider* prov, QWidget* parent)
    : QScrollArea(parent), m_fonts(fonts), m_prov(prov) {
    setObjectName("panel");
    setWidgetResizable(true);
    setMinimumWidth(320);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* root = new QWidget;
    root->setObjectName("panel");
    auto* lay = new QVBoxLayout(root);
    lay->setContentsMargins(16, 12, 16, 16);
    lay->setSpacing(6);

    // ---------------------------------------------------------------- header: what is selected + quick actions
    auto* head = new QHBoxLayout;
    m_title = new QLabel;
    m_title->setObjectName("title");
    head->addWidget(m_title, 1);
    m_actions = new QWidget;
    auto* al = new QHBoxLayout(m_actions);
    al->setContentsMargins(0, 0, 0, 0);
    al->setSpacing(2);
    m_groupBtn = iconButton("group", QStringLiteral("Nhóm lại (Ctrl+G)"));
    m_ungroupBtn = iconButton("ungroup", QStringLiteral("Tách nhóm (Ctrl+Shift+G)"));
    auto* dup = iconButton("copy", QStringLiteral("Nhân bản (Ctrl+D)"));
    m_lockBtn = iconButton("lock", QStringLiteral("Khóa"), true, "lockButton");
    m_hideBtn = iconButton("eye-off", QStringLiteral("Ẩn"), true, "hideButton");
    auto* del = iconButton("trash", QStringLiteral("Xóa (Delete)"));
    for (auto* b : {m_groupBtn, m_ungroupBtn, dup, m_lockBtn, m_hideBtn, del}) al->addWidget(b);
    head->addWidget(m_actions);
    lay->addLayout(head);
    connect(m_groupBtn, &QToolButton::clicked, this, [this] { if (m_ids.size() > 1) group(*m_model, m_page, m_ids); emit selectionReplaced(m_ids); });
    connect(m_ungroupBtn, &QToolButton::clicked, this, [this] { ungroup(*m_model, m_page, m_ids); emit selectionReplaced(m_ids); });
    connect(dup, &QToolButton::clicked, this, [this] { emit selectionReplaced(duplicateElements(*m_model, m_page, m_ids, QPointF(4, 4))); });
    connect(del, &QToolButton::clicked, this, [this] { removeElements(*m_model, m_page, m_ids); emit selectionReplaced({}); });
    connect(m_lockBtn, &QToolButton::toggled, this, [this](bool v) { if (!m_updating) setLocked(*m_model, m_page, m_ids, v); });
    connect(m_hideBtn, &QToolButton::toggled, this, [this](bool v) { if (!m_updating) ni::setHidden(*m_model, m_page, m_ids, v); });

    m_empty = new QLabel(QStringLiteral("Chọn chữ, ảnh hoặc decor trên trang để chỉnh.\n\nBấm một lần chọn cả cụm chữ · bấm đúp để chọn từng dòng."));
    static_cast<QLabel*>(m_empty)->setWordWrap(true);
    m_empty->setObjectName("muted");
    lay->addWidget(m_empty);

    // ---------------------------------------------------------------- geometry
    m_geom = new QWidget;
    auto* gl = new QVBoxLayout(m_geom);
    gl->setContentsMargins(0, 0, 0, 0);
    gl->setSpacing(6);
    section(gl, QStringLiteral("VỊ TRÍ & KÍCH THƯỚC"));
    auto* alignRow = new QHBoxLayout;
    alignRow->setSpacing(2);
    const char* alignIcons[] = {"align-horizontal-justify-start", "align-horizontal-justify-center", "align-horizontal-justify-end",
                                "align-vertical-justify-start", "align-vertical-justify-center", "align-vertical-justify-end"};
    const QString alignTips[] = {QStringLiteral("Sát trái trang"), QStringLiteral("Giữa ngang trang"), QStringLiteral("Sát phải trang"),
                                 QStringLiteral("Sát trên trang"), QStringLiteral("Giữa dọc trang"), QStringLiteral("Sát dưới trang")};
    for (int i = 0; i < 6; ++i) {
        auto* b = iconButton(alignIcons[i], alignTips[i]);
        connect(b, &QToolButton::clicked, this, [this, i] { alignToPage(i); });
        alignRow->addWidget(b);
    }
    alignRow->addStretch();
    gl->addLayout(alignRow);

    m_single = new QWidget;
    auto* sg = new QGridLayout(m_single);
    sg->setContentsMargins(0, 0, 0, 0);
    sg->setHorizontalSpacing(10);
    sg->setVerticalSpacing(6);
    m_x = spin("xSpin", -5000, 5000, 0.5, 1, " mm");
    m_y = spin("ySpin", -5000, 5000, 0.5, 1, " mm");
    m_w = spin("wSpin", 1, 5000, 0.5, 1, " mm");
    m_h = spin("hSpin", 1, 5000, 0.5, 1, " mm");
    m_ratio = iconButton("lock", QStringLiteral("Khóa tỉ lệ rộng/cao"), true, "ratioLock");
    sg->addWidget(field("X", m_x), 0, 0);
    sg->addWidget(field("Y", m_y), 0, 1);
    sg->addWidget(field(QStringLiteral("Rộng"), m_w), 1, 0);
    sg->addWidget(field(QStringLiteral("Cao"), m_h, m_ratio), 1, 1);
    m_rot = spin("rotSpin", -360, 360, 1, 1, "°");
    sg->addWidget(sliderField(QStringLiteral("Xoay"), m_rot, -180, 180), 2, 0, 1, 2);
    gl->addWidget(m_single);

    m_multi = new QWidget;
    auto* mg = new QGridLayout(m_multi);
    mg->setContentsMargins(0, 0, 0, 0);
    mg->setHorizontalSpacing(10);
    m_gx = spin("groupX", -5000, 5000, 0.5, 1, " mm");
    m_gy = spin("groupY", -5000, 5000, 0.5, 1, " mm");
    m_groupScale = spin("groupScale", 5, 1000, 5, 0, " %");
    m_groupScale->setToolTip(QStringLiteral("Thu phóng cả cụm (cỡ chữ đổi theo)"));
    mg->addWidget(field("X", m_gx), 0, 0);
    mg->addWidget(field("Y", m_gy), 0, 1);
    mg->addWidget(field(QStringLiteral("Thu phóng"), m_groupScale), 1, 0, 1, 2);
    gl->addWidget(m_multi);
    m_opacity = spin("opacitySpin", 0, 100, 1, 0, " %");
    gl->addWidget(sliderField(QStringLiteral("Độ đậm"), m_opacity, 0, 100));
    lay->addWidget(m_geom);

    auto geom = [this](int f, QDoubleSpinBox* sb, const std::function<void(Element&, double)>& fn) {
        connect(sb, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this, f, fn](double v) {
            if (!m_updating) editCurrent(f, [&](Element& e) { fn(e, v); }, QStringLiteral("Sửa thông số"));
        });
    };
    geom(FX, m_x, [](Element& e, double v) { e.rectMm.moveLeft(v); });
    geom(FY, m_y, [](Element& e, double v) { e.rectMm.moveTop(v); });
    geom(FW, m_w, [this](Element& e, double v) {
        const double r = e.rectMm.height() / std::max(1e-6, e.rectMm.width());
        if (m_ratio->isChecked()) e = scaledElement(e, e.rectMm.topLeft(), v / std::max(1e-6, e.rectMm.width()));
        else e.rectMm.setWidth(v);
        Q_UNUSED(r);
    });
    geom(FH, m_h, [this](Element& e, double v) {
        if (m_ratio->isChecked()) e = scaledElement(e, e.rectMm.topLeft(), v / std::max(1e-6, e.rectMm.height()));
        else e.rectMm.setHeight(v);
    });
    geom(FRot, m_rot, [](Element& e, double v) { e.rotationDeg = v; });
    geom(FOpacity, m_opacity, [](Element& e, double v) { e.opacity = v / 100.0; });
    auto moveGroup = [this](int f, bool horizontal) {
        return [this, f, horizontal](double v) {
            if (m_updating) return;
            const QRectF b = selectionBounds();
            const double d = v - (horizontal ? b.left() : b.top());
            editCurrent(f, [&](Element& e) { e.rectMm.translate(horizontal ? d : 0, horizontal ? 0 : d); }, QStringLiteral("Di chuyển"));
        };
    };
    connect(m_gx, qOverload<double>(&QDoubleSpinBox::valueChanged), this, moveGroup(FGroupX, true));
    connect(m_gy, qOverload<double>(&QDoubleSpinBox::valueChanged), this, moveGroup(FGroupY, false));
    connect(m_groupScale, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this](double v) {
        if (m_updating || qFuzzyCompare(v, 100.0)) return;
        scaleElements(*m_model, m_page, selectedElements(), selectionBounds().topLeft(), v / 100.0, key(FGroupScale));
        // the model's refresh resets the field to 100 %: each step scales relative to the current size
    });

    // ---------------------------------------------------------------- text
    m_textSec = new QWidget;
    auto* tl = new QVBoxLayout(m_textSec);
    tl->setContentsMargins(0, 0, 0, 0);
    tl->setSpacing(6);
    section(tl, QStringLiteral("CHỮ"));
    m_text = new QPlainTextEdit;
    m_text->setObjectName("textEdit");
    m_text->setMaximumHeight(72);
    m_text->setPlaceholderText(QStringLiteral("Nội dung chữ"));
    tl->addWidget(m_text);
    m_fontBtn = new QPushButton;
    m_fontBtn->setObjectName("fontButton");
    m_fontBtn->setMinimumHeight(34);
    m_fontBtn->setStyleSheet("text-align: left; padding-left: 10px;");
    tl->addWidget(m_fontBtn);
    auto* row1 = new QHBoxLayout;
    m_weight = new QComboBox;
    m_weight->setObjectName("weightBox");
    m_weight->setToolTip(QStringLiteral("Độ đậm của font"));
    m_size = spin("sizeSpin", 2, 2000, 1, 1, " pt");
    row1->addWidget(m_weight, 1);
    row1->addWidget(m_size, 1);
    tl->addLayout(row1);
    auto* row2 = new QHBoxLayout;
    row2->setSpacing(2);
    m_alignL = iconButton("text-align-start", QStringLiteral("Căn trái"), true, "alignLeft");
    m_alignC = iconButton("text-align-center", QStringLiteral("Căn giữa"), true, "alignCenter");
    m_alignR = iconButton("text-align-end", QStringLiteral("Căn phải"), true, "alignRight");
    auto* alignGroup = new QButtonGroup(this);
    for (auto* b : {m_alignL, m_alignC, m_alignR}) { alignGroup->addButton(b); row2->addWidget(b); }
    row2->addSpacing(10);
    m_upper = iconButton("case-upper", QStringLiteral("IN HOA"), true, "upperButton");
    row2->addWidget(m_upper);
    row2->addStretch();
    tl->addLayout(row2);
    m_color = new ColorField("textColor");
    auto* colorRow = new QHBoxLayout;
    auto* colorLabel = new QLabel(QStringLiteral("Màu"));
    colorLabel->setObjectName("muted");
    colorLabel->setMinimumWidth(52);
    colorRow->addWidget(colorLabel);
    colorRow->addWidget(m_color, 1);
    tl->addLayout(colorRow);
    m_spacing = spin("spacingSpin", -50, 500, 1, 0, " %");
    m_lineH = spin("lineSpin", 0.5, 4, 0.05, 2, "");
    tl->addWidget(sliderField(QStringLiteral("Giãn chữ"), m_spacing, -20, 150));
    tl->addWidget(sliderField(QStringLiteral("Giãn dòng"), m_lineH, 0.6, 2.5));
    m_fit = new QCheckBox(QStringLiteral("Tự co chữ vừa khung"));
    tl->addWidget(m_fit);
    lay->addWidget(m_textSec);

    m_effectSec = new QWidget;
    auto* el = new QVBoxLayout(m_effectSec);
    el->setContentsMargins(0, 0, 0, 0);
    el->setSpacing(6);
    section(el, QStringLiteral("HIỆU ỨNG CHỮ"));
    m_shadow = new QCheckBox(QStringLiteral("Đổ bóng"));
    m_shadowColor = new ColorField("shadowColor");
    el->addWidget(m_shadow);
    el->addWidget(m_shadowColor);
    m_shadowBlur = spin("shadowBlurSpin", 0, 30, 0.1, 1, " mm");
    m_shadowDx = spin("shadowDxSpin", -20, 20, 0.1, 1, " mm");
    m_shadowDy = spin("shadowDySpin", -20, 20, 0.1, 1, " mm");
    el->addWidget(sliderField(QStringLiteral("Độ nhòe"), m_shadowBlur, 0, 10));
    auto* sh = new QHBoxLayout;
    sh->addWidget(field(QStringLiteral("Lệch X"), m_shadowDx));
    sh->addWidget(field(QStringLiteral("Lệch Y"), m_shadowDy));
    el->addLayout(sh);
    m_outline = new QCheckBox(QStringLiteral("Viền chữ"));
    m_outlineColor = new ColorField("outlineColor");
    m_outlineW = spin("outlineSpin", 0.05, 10, 0.05, 2, " mm");
    el->addWidget(m_outline);
    el->addWidget(m_outlineColor);
    el->addWidget(sliderField(QStringLiteral("Độ dày"), m_outlineW, 0.05, 3));
    lay->addWidget(m_effectSec);

    m_pickerPopup = new QWidget(this, Qt::Popup);
    m_pickerPopup->setObjectName("panel");
    m_pickerPopup->setAttribute(Qt::WA_StyledBackground);
    auto* pl = new QVBoxLayout(m_pickerPopup);
    m_picker = new FontPicker(m_fonts);
    pl->addWidget(m_picker);
    m_pickerPopup->resize(400, 520);
    connect(m_fontBtn, &QPushButton::clicked, this, [this] {
        m_pickerPopup->move(m_fontBtn->mapToGlobal(QPoint(m_fontBtn->width() - m_pickerPopup->width(), m_fontBtn->height() + 4)));
        m_pickerPopup->show();
    });
    connect(m_picker, &FontPicker::fontChosen, this, [this](const QString& fam) {
        editText(FStyle, [&](TextStyle& s) { s.family = fam; s.styleName.clear(); }, QStringLiteral("Đổi font"));
        m_pickerPopup->hide();
    });
    m_text->installEventFilter(this);
    connect(m_text, &QPlainTextEdit::textChanged, this, [this] {
        if (m_updating || m_ids.size() != 1) return;
        const QString v = m_text->toPlainText().normalized(QString::NormalizationForm_C);
        editCurrent(FText, [&](Element& e) { if (auto* t = std::get_if<TextElement>(&e.data)) t->text = v; }, QStringLiteral("Sửa chữ"));
    });
    auto styleSpin = [this](int f, QDoubleSpinBox* sb, const std::function<void(TextStyle&, double)>& fn) {
        connect(sb, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this, f, fn](double v) {
            if (!m_updating) editText(f, [&](TextStyle& s) { fn(s, v); }, QStringLiteral("Kiểu chữ"));
        });
    };
    connect(m_size, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this](double v) {
        if (!m_updating) setTextSizes(*m_model, m_page, m_ids, v, key(FSize));
    });
    styleSpin(FSpacing, m_spacing, [](TextStyle& s, double v) { s.letterSpacingPct = v; });
    styleSpin(FLineH, m_lineH, [](TextStyle& s, double v) { s.lineHeight = v; });
    styleSpin(FShadowBlur, m_shadowBlur, [](TextStyle& s, double v) { s.shadowBlurMm = v; });
    styleSpin(FShadowDx, m_shadowDx, [](TextStyle& s, double v) { s.shadowOffsetMm.setX(v); });
    styleSpin(FShadowDy, m_shadowDy, [](TextStyle& s, double v) { s.shadowOffsetMm.setY(v); });
    styleSpin(FOutlineW, m_outlineW, [](TextStyle& s, double v) { s.outlineWidthMm = v; });
    auto styleCheck = [this](QAbstractButton* cb, const std::function<void(TextStyle&, bool)>& fn) {
        connect(cb, &QAbstractButton::toggled, this, [this, fn](bool v) {
            if (!m_updating) editText(FStyle, [&](TextStyle& s) { fn(s, v); }, QStringLiteral("Kiểu chữ"));
        });
    };
    styleCheck(m_upper, [](TextStyle& s, bool v) { s.uppercase = v; });
    styleCheck(m_fit, [](TextStyle& s, bool v) { s.fitToBox = v; });
    styleCheck(m_shadow, [](TextStyle& s, bool v) { s.shadow = v; });
    styleCheck(m_outline, [](TextStyle& s, bool v) { s.outline = v; });
    auto alignTo = [this](QToolButton* b, Qt::Alignment a) {
        connect(b, &QToolButton::clicked, this, [this, a] { editText(FStyle, [&](TextStyle& s) { s.align = a; }, QStringLiteral("Căn lề")); });
    };
    alignTo(m_alignL, Qt::AlignLeft);
    alignTo(m_alignC, Qt::AlignHCenter);
    alignTo(m_alignR, Qt::AlignRight);
    connect(m_weight, &QComboBox::activated, this, [this](int i) {
        const QString st = m_weight->itemText(i);
        editText(FStyle, [&](TextStyle& s) { s.styleName = st; }, QStringLiteral("Độ đậm chữ"));
    });
    auto colorEdit = [this](ColorField* f, int fieldId, const std::function<QColor&(TextStyle&)>& ref) {
        connect(f, &ColorField::colorEdited, this, [this, fieldId, ref](const QColor& c, bool) {
            if (!m_updating) editText(fieldId, [&](TextStyle& s) { ref(s) = c; }, QStringLiteral("Màu"));
        });
    };
    colorEdit(m_color, FColor, [](TextStyle& s) -> QColor& { return s.color; });
    colorEdit(m_shadowColor, FShadowColor, [](TextStyle& s) -> QColor& { return s.shadowColor; });
    colorEdit(m_outlineColor, FOutlineColor, [](TextStyle& s) -> QColor& { return s.outlineColor; });

    // ---------------------------------------------------------------- image
    m_imageSec = new QWidget;
    auto* il = new QVBoxLayout(m_imageSec);
    il->setContentsMargins(0, 0, 0, 0);
    il->setSpacing(6);
    section(il, QStringLiteral("ẢNH"));
    auto* imgBtns = new QHBoxLayout;
    auto* cropBtn = new QPushButton(nicon("crop"), QStringLiteral(" Cắt"));
    auto* replaceBtn = new QPushButton(nicon("image-plus"), QStringLiteral(" Thay"));
    auto* refitBtn = new QPushButton(nicon("scan-eye"), QStringLiteral(" Vừa khung"));
    for (auto* b : {cropBtn, replaceBtn, refitBtn}) imgBtns->addWidget(b);
    il->addLayout(imgBtns);
    m_radius = spin("radiusSpin", 0, 500, 0.5, 1, " mm");
    m_border = spin("borderSpin", 0, 100, 0.5, 1, " mm");
    il->addWidget(sliderField(QStringLiteral("Bo góc"), m_radius, 0, 60));
    il->addWidget(sliderField(QStringLiteral("Viền"), m_border, 0, 20));
    m_borderColor = new ColorField("borderColor");
    il->addWidget(m_borderColor);
    auto* cropHint = new QLabel(QStringLiteral("Nhấp đúp vào ảnh để kéo / phóng trong khung. Ctrl + kéo sang khung khác để đổi chỗ."));
    cropHint->setWordWrap(true);
    cropHint->setObjectName("muted");
    il->addWidget(cropHint);
    lay->addWidget(m_imageSec);
    auto imgSpin = [this](int f, QDoubleSpinBox* sb, bool radius) {
        connect(sb, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this, f, radius](double v) {
            if (!m_updating) editCurrent(f, [&](Element& e) { if (auto* im = std::get_if<ImageElement>(&e.data)) (radius ? im->cornerRadiusMm : im->borderMm) = v; }, QStringLiteral("Kiểu khung ảnh"));
        });
    };
    imgSpin(FRadius, m_radius, true);
    imgSpin(FBorder, m_border, false);
    connect(m_borderColor, &ColorField::colorEdited, this, [this](const QColor& c, bool) {
        if (!m_updating) editCurrent(FStyle, [&](Element& e) { if (auto* im = std::get_if<ImageElement>(&e.data)) im->borderColor = c; }, QStringLiteral("Màu viền"));
    });
    connect(cropBtn, &QPushButton::clicked, this, [this] { if (!m_ids.isEmpty()) emit requestCropTool(m_ids.first()); });
    connect(replaceBtn, &QPushButton::clicked, this, [this] { if (!m_ids.isEmpty()) emit requestReplaceImage(m_ids.first()); });
    connect(refitBtn, &QPushButton::clicked, this, [this] {
        const Element* e = current();
        const auto* im = e ? std::get_if<ImageElement>(&e->data) : nullptr;
        if (!im || im->path.isEmpty() || !m_prov) return;
        const ImageInfo inf = m_prov->info(im->path);
        if (inf.exists) setCrop(*m_model, m_page, e->id, autoFill(inf.sizePx, e->rectMm.size(), QPointF(0.5, 0.4)), -1);
    });

    // ---------------------------------------------------------------- decoration
    m_decoSec = new QWidget;
    auto* dl = new QVBoxLayout(m_decoSec);
    dl->setContentsMargins(0, 0, 0, 0);
    section(dl, QStringLiteral("DECOR"));
    m_tint = new ColorField("tintColor");
    dl->addWidget(m_tint);
    lay->addWidget(m_decoSec);
    connect(m_tint, &ColorField::colorEdited, this, [this](const QColor& c, bool) {
        if (m_updating) return;
        editCurrent(FStyle, [&](Element& e) { if (auto* d = std::get_if<DecorationElement>(&e.data)) d->tint = c; }, QStringLiteral("Màu decor"));
    });

    // ---------------------------------------------------------------- page background
    m_pageSec = new QWidget;
    auto* pgl = new QVBoxLayout(m_pageSec);
    pgl->setContentsMargins(0, 0, 0, 0);
    pgl->setSpacing(6);
    section(pgl, QStringLiteral("NỀN TRANG"));
    m_bgColor = new ColorField("bgColor");
    pgl->addWidget(m_bgColor);
    m_texture = new QComboBox;
    m_texture->addItem(QStringLiteral("Không dùng giấy nền"), QString());
    QFile tf2(ni::assetsDir() + "/textures/index.json");
    if (tf2.open(QIODevice::ReadOnly))
        for (const auto& v : QJsonDocument::fromJson(tf2.readAll()).array()) m_texture->addItem(v.toObject()["label"].toString(), v.toObject()["id"].toString());
    pgl->addWidget(m_texture);
    auto* blurBtn = new QPushButton(nicon("image"), QStringLiteral(" Nền mờ từ ảnh…"));
    pgl->addWidget(blurBtn);
    lay->addWidget(m_pageSec);
    connect(m_bgColor, &ColorField::colorEdited, this, [this](const QColor& c, bool) {
        if (m_updating) return;
        Background b = m_model->doc().pages[m_page].background;
        b.kind = Background::Color;
        b.color = c;
        setBackground(*m_model, m_page, b);
    });
    connect(m_texture, &QComboBox::activated, this, [this](int i) {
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

QLabel* PropertiesPanel::section(QVBoxLayout* l, const QString& title) {
    auto* s = new QLabel(title);
    s->setObjectName("sectionTitle");
    l->addWidget(s);
    return s;
}

QDoubleSpinBox* PropertiesPanel::spin(const QString& name, double min, double max, double step, int decimals, const QString& suffix) {
    auto* s = new QDoubleSpinBox;
    s->setObjectName(name);
    s->setRange(min, max);
    s->setSingleStep(step);
    s->setDecimals(decimals);
    s->setSuffix(suffix);
    s->setKeyboardTracking(false);
    s->setButtonSymbols(QAbstractSpinBox::NoButtons);
    s->setMinimumWidth(70);
    return s;
}

QWidget* PropertiesPanel::field(const QString& label, QDoubleSpinBox* sb, QWidget* trailing) {
    auto* w = new QWidget;
    auto* l = new QHBoxLayout(w);
    l->setContentsMargins(0, 0, 0, 0);
    l->setSpacing(6);
    auto* lab = new ScrubLabel(label, sb);
    lab->setMinimumWidth(label.size() <= 2 ? 14 : 52);
    l->addWidget(lab);
    l->addWidget(sb, 1);
    if (trailing) l->addWidget(trailing);
    return w;
}

QWidget* PropertiesPanel::sliderField(const QString& label, QDoubleSpinBox* sb, double lo, double hi) {
    auto* w = new QWidget;
    auto* l = new QHBoxLayout(w);
    l->setContentsMargins(0, 0, 0, 0);
    l->setSpacing(8);
    l->addWidget(new ScrubLabel(label, sb));
    auto* sl = new QSlider(Qt::Horizontal);
    sl->setObjectName(sb->objectName() + "Slider");
    sl->setRange(0, 1000);
    l->addWidget(sl, 1);
    sb->setFixedWidth(78);
    l->addWidget(sb);
    auto toSlider = [sb, sl, lo, hi](double v) {
        const QSignalBlocker b(sl);
        sl->setValue(qRound(std::clamp((v - lo) / (hi - lo), 0.0, 1.0) * 1000));
        Q_UNUSED(sb);
    };
    connect(sb, qOverload<double>(&QDoubleSpinBox::valueChanged), sl, toSlider);
    connect(sl, &QSlider::valueChanged, sb, [sb, lo, hi](int v) { sb->setValue(lo + (hi - lo) * v / 1000.0); });
    return w;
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
    if (obj == m_text && ev->type() == QEvent::FocusOut && m_ids.size() == 1) {
        const Element* e = current();
        const auto* t = e ? std::get_if<TextElement>(&e->data) : nullptr;
        const QString clean = normalizeInput(m_text->toPlainText());
        if (t && clean != t->text) editCurrent(FText, [&](Element& el) { if (auto* tt = std::get_if<TextElement>(&el.data)) tt->text = clean; }, QStringLiteral("Sửa chữ"));
    }
    return QScrollArea::eventFilter(obj, ev);
}

const Element* PropertiesPanel::current() const {
    if (!m_model || m_ids.isEmpty() || m_page >= m_model->doc().pages.size()) return nullptr;
    // prefer the first text element so text fields show something meaningful for a mixed group
    const Element* first = nullptr;
    for (const auto& e : m_model->doc().pages[m_page].elements) {
        if (!m_ids.contains(e.id)) continue;
        if (e.kind == ElementKind::Text) return &e;
        if (!first) first = &e;
    }
    return first;
}

QVector<Element> PropertiesPanel::selectedElements() const {
    QVector<Element> out;
    if (!m_model || m_page >= m_model->doc().pages.size()) return out;
    for (const auto& e : m_model->doc().pages[m_page].elements) if (m_ids.contains(e.id)) out << e;
    return out;
}

QRectF PropertiesPanel::selectionBounds() const {
    QRectF u;
    for (const auto& e : selectedElements()) u = u.isNull() ? e.rectMm : u.united(e.rectMm);
    return u;
}

int PropertiesPanel::key(int f) {
    if (f != m_lastField) {
        ++m_session;
        m_lastField = f;
    }
    return 50000 + (m_session % 10000) * 40 + f;
}

void PropertiesPanel::editCurrent(int f, const std::function<void(Element&)>& fn, const QString& label) {
    if (!m_model || m_ids.isEmpty()) return;
    const QStringList ids = m_ids;
    m_model->editPage(m_page, [&](Page& p) {
        for (auto& e : p.elements)
            if (ids.contains(e.id) && (!e.locked || f == FText || f >= FSize)) fn(e);
    }, label, f == FStyle ? -1 : key(f));
}

void PropertiesPanel::editText(int f, const std::function<void(TextStyle&)>& fn, const QString& label) {
    editCurrent(f, [&](Element& e) { if (auto* t = std::get_if<TextElement>(&e.data)) fn(t->style); }, label);
}

void PropertiesPanel::alignToPage(int how) {
    if (!m_model || m_ids.isEmpty()) return;
    const QRectF b = selectionBounds();
    const Document& d = m_model->doc();
    QRectF page(QPointF(0, 0), d.canvasSizeMm());
    if (d.settings.spread) {
        const double w = d.settings.pageSizeMm.width();
        page = b.center().x() < w ? QRectF(0, 0, w, page.height()) : QRectF(w, 0, w, page.height());
    }
    QPointF delta;
    switch (how) {
        case 0: delta.setX(page.left() - b.left()); break;
        case 1: delta.setX(page.center().x() - b.center().x()); break;
        case 2: delta.setX(page.right() - b.right()); break;
        case 3: delta.setY(page.top() - b.top()); break;
        case 4: delta.setY(page.center().y() - b.center().y()); break;
        default: delta.setY(page.bottom() - b.bottom()); break;
    }
    editCurrent(FStyle, [&](Element& e) { e.rectMm.translate(delta); }, QStringLiteral("Căn theo trang"));
}

void PropertiesPanel::refresh() {
    m_updating = true;
    const Element* e = current();
    const bool any = e != nullptr;
    const bool multi = m_ids.size() > 1;
    const auto sel = selectedElements();
    bool anyText = false, allSameGroup = !sel.isEmpty() && !sel.first().groupId.isEmpty();
    for (const auto& s : sel) {
        anyText |= s.kind == ElementKind::Text;
        allSameGroup &= s.groupId == sel.first().groupId;
    }
    m_empty->setVisible(!any);
    m_actions->setVisible(any);
    m_geom->setVisible(any);
    m_single->setVisible(any && !multi);
    m_multi->setVisible(any && multi);
    m_textSec->setVisible(any && anyText);
    m_effectSec->setVisible(any && anyText);
    m_text->setEnabled(!multi);
    m_imageSec->setVisible(any && !multi && e->kind == ElementKind::Image);
    m_decoSec->setVisible(any && !anyText && e->kind == ElementKind::Decoration);
    m_pageSec->setVisible(!any && m_model && m_page < m_model->doc().pages.size());
    m_groupBtn->setVisible(multi && !allSameGroup);
    m_ungroupBtn->setVisible(any && allSameGroup);
    m_title->setText(!any ? QStringLiteral("Trang") : multi ? (allSameGroup ? QStringLiteral("Cụm chữ · %1 phần").arg(sel.size()) : QStringLiteral("%1 đối tượng").arg(sel.size()))
                     : e->kind == ElementKind::Text ? QStringLiteral("Chữ") : e->kind == ElementKind::Image ? QStringLiteral("Ảnh") : QStringLiteral("Decor"));
    if (any) {
        m_lockBtn->setChecked(e->locked);
        m_hideBtn->setChecked(e->hidden);
        m_opacity->setValue(e->opacity * 100);
        if (multi) {
            const QRectF b = selectionBounds();
            m_gx->setValue(b.x());
            m_gy->setValue(b.y());
            m_groupScale->setValue(100);
        } else {
            m_x->setValue(e->rectMm.x()); m_y->setValue(e->rectMm.y());
            m_w->setValue(e->rectMm.width()); m_h->setValue(e->rectMm.height());
            m_rot->setValue(e->rotationDeg);
        }
        if (auto* t = std::get_if<TextElement>(&e->data)) {
            if (!multi && m_text->toPlainText().normalized(QString::NormalizationForm_C) != t->text) m_text->setPlainText(t->text);
            if (multi) m_text->setPlainText(QStringLiteral("(bấm đúp vào một dòng trên trang để sửa nội dung)"));
            m_fontBtn->setText(t->style.family.isEmpty() ? QStringLiteral("(Mặc định)") : t->style.family);
            QFont f(t->style.family);
            f.setPixelSize(16);
            m_fontBtn->setFont(f);
            m_picker->setCurrentFamily(t->style.family);
            m_weight->clear();
            QStringList styles = QFontDatabase::styles(t->style.family);
            if (styles.isEmpty()) styles << QStringLiteral("Regular");
            m_weight->addItems(styles);
            m_weight->setCurrentText(t->style.styleName.isEmpty() ? styles.first() : t->style.styleName);
            m_size->setValue(t->style.sizePt);
            m_color->setColor(t->style.color);
            m_spacing->setValue(t->style.letterSpacingPct);
            m_lineH->setValue(t->style.lineHeight);
            m_alignL->setChecked(t->style.align & Qt::AlignLeft);
            m_alignR->setChecked(t->style.align & Qt::AlignRight);
            m_alignC->setChecked(!(t->style.align & (Qt::AlignLeft | Qt::AlignRight)));
            m_upper->setChecked(t->style.uppercase);
            m_fit->setChecked(t->style.fitToBox);
            m_shadow->setChecked(t->style.shadow);
            m_shadowColor->setColor(t->style.shadowColor);
            m_shadowBlur->setValue(t->style.shadowBlurMm);
            m_shadowDx->setValue(t->style.shadowOffsetMm.x());
            m_shadowDy->setValue(t->style.shadowOffsetMm.y());
            m_outline->setChecked(t->style.outline);
            m_outlineColor->setColor(t->style.outlineColor);
            m_outlineW->setValue(t->style.outlineWidthMm);
        } else if (auto* im = std::get_if<ImageElement>(&e->data)) {
            m_radius->setValue(im->cornerRadiusMm);
            m_border->setValue(im->borderMm);
            m_borderColor->setColor(im->borderColor);
        } else if (auto* d = std::get_if<DecorationElement>(&e->data)) {
            m_tint->setColor(d->tint);
        }
    } else if (m_model && m_page < m_model->doc().pages.size()) {
        const Background& b = m_model->doc().pages[m_page].background;
        m_bgColor->setColor(b.color);
        m_texture->setCurrentIndex(std::max(0, m_texture->findData(b.kind == Background::Texture ? b.textureId : QString())));
    }
    m_updating = false;
}

}  // namespace ni
