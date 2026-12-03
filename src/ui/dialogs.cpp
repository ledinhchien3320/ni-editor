#include "dialogs.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QUrl>
#include <QMimeData>
#include <QDragEnterEvent>
#include <QDirIterator>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QImageReader>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QVBoxLayout>
#include "document_json.h"
#include "image_source.h"

namespace ni {

namespace {
QDialogButtonBox* okCancel(QDialog* d, const QString& ok) {
    auto* bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    bb->button(QDialogButtonBox::Ok)->setText(ok);
    bb->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("Hủy"));
    QObject::connect(bb, &QDialogButtonBox::accepted, d, &QDialog::accept);
    QObject::connect(bb, &QDialogButtonBox::rejected, d, &QDialog::reject);
    return bb;
}
Page emptyPage() {
    Page p;
    p.id = newId();
    return p;
}
}  // namespace

// ---------------------------------------------------------------- NewDocumentDialog
NewDocumentDialog::NewDocumentDialog(QWidget* parent) : QDialog(parent) {
    setWindowTitle(QStringLiteral("Tạo thiết kế mới"));
    resize(640, 380);
    auto* lay = new QHBoxLayout;
    m_kinds = new QListWidget;
    m_kinds->addItems({QStringLiteral("Decor chữ lên ảnh"), QStringLiteral("Ghép ảnh / Behind the scenes"), QStringLiteral("Mạng xã hội"),
                       QStringLiteral("Album"), QStringLiteral("Khổ tùy chỉnh")});
    m_kinds->setFixedWidth(220);
    lay->addWidget(m_kinds);
    m_stack = new QStackedWidget;
    lay->addWidget(m_stack, 1);

    auto* photoPage = new QWidget;
    auto* pf = new QFormLayout(photoPage);
    m_photo = new QLineEdit;
    auto* browse = new QPushButton(QStringLiteral("Chọn ảnh…"));
    pf->addRow(QStringLiteral("Ảnh"), m_photo);
    pf->addRow(browse);
    pf->addRow(new QLabel(QStringLiteral("Trang thiết kế có đúng kích thước và độ phân giải của ảnh.")));
    connect(browse, &QPushButton::clicked, this, [this] {
        const QString f = QFileDialog::getOpenFileName(this, QStringLiteral("Chọn ảnh"), QString(), QStringLiteral("Ảnh (*.jpg *.jpeg *.png *.tif *.tiff)"));
        if (!f.isEmpty()) m_photo->setText(f);
    });
    m_stack->addWidget(photoPage);

    auto* collagePage = new QWidget;
    auto* cf = new QFormLayout(collagePage);
    m_collageSize = new QComboBox;
    for (const auto& p : sizePresets())
        if (p.kind == DocKind::Collage) m_collageSize->addItem(p.label, p.id);
    m_collageSize->addItem(QStringLiteral("Vuông 30×30 cm"), "collage-30x30");
    m_collageSize->addItem(QStringLiteral("Ảnh 20×30 cm dọc"), "collage-20x30-p");
    m_collageSize->addItem(QStringLiteral("Ảnh 30×20 cm ngang"), "collage-20x30-l");
    cf->addRow(QStringLiteral("Khổ"), m_collageSize);
    m_stack->addWidget(collagePage);

    auto* socialPage = new QWidget;
    auto* sf = new QFormLayout(socialPage);
    m_socialSize = new QComboBox;
    for (const auto& p : sizePresets())
        if (p.kind == DocKind::Social) m_socialSize->addItem(p.label, p.id);
    sf->addRow(QStringLiteral("Khổ"), m_socialSize);
    m_stack->addWidget(socialPage);

    auto* albumPage = new QWidget;
    auto* af = new QFormLayout(albumPage);
    m_albumSize = new QComboBox;
    m_albumSize->addItem("25 × 30 cm", "25x30");
    m_albumSize->addItem("25 × 35 cm", "25x35");
    m_albumSize->addItem("30 × 40 cm", "30x40");
    m_portrait = new QCheckBox(QStringLiteral("Khổ dọc"));
    m_portrait->setChecked(true);
    m_spread = new QCheckBox(QStringLiteral("Thiết kế theo trang đôi"));
    m_spread->setChecked(true);
    m_albumPages = new QSpinBox;
    m_albumPages->setRange(1, 200);
    m_albumPages->setValue(10);
    af->addRow(QStringLiteral("Khổ album"), m_albumSize);
    af->addRow(m_portrait);
    af->addRow(m_spread);
    af->addRow(QStringLiteral("Số trang"), m_albumPages);
    m_stack->addWidget(albumPage);

    auto* customPage = new QWidget;
    auto* xf = new QFormLayout(customPage);
    m_customW = new QDoubleSpinBox;
    m_customH = new QDoubleSpinBox;
    for (auto* s : {m_customW, m_customH}) { s->setRange(1, 300); s->setSuffix(" cm"); s->setDecimals(1); }
    m_customW->setValue(20);
    m_customH->setValue(30);
    m_customDpi = new QSpinBox;
    m_customDpi->setRange(72, 1200);
    m_customDpi->setValue(300);
    m_customBleed = new QDoubleSpinBox;
    m_customBleed->setRange(0, 20);
    m_customBleed->setValue(3);
    m_customBleed->setSuffix(" mm");
    m_customPages = new QSpinBox;
    m_customPages->setRange(1, 200);
    xf->addRow(QStringLiteral("Rộng"), m_customW);
    xf->addRow(QStringLiteral("Cao"), m_customH);
    xf->addRow("DPI", m_customDpi);
    xf->addRow(QStringLiteral("Lề xén"), m_customBleed);
    xf->addRow(QStringLiteral("Số trang"), m_customPages);
    m_stack->addWidget(customPage);

    auto* outer = new QVBoxLayout(this);
    outer->addLayout(lay, 1);
    outer->addWidget(okCancel(this, QStringLiteral("Tạo")));
    connect(m_kinds, &QListWidget::currentRowChanged, m_stack, &QStackedWidget::setCurrentIndex);
    m_kinds->setCurrentRow(3);
}

void NewDocumentDialog::selectAlbum(const QString& size, bool portrait, bool spread, int pages) {
    m_kinds->setCurrentRow(3);
    m_albumSize->setCurrentIndex(std::max(0, m_albumSize->findData(size)));
    m_portrait->setChecked(portrait);
    m_spread->setChecked(spread);
    m_albumPages->setValue(pages);
}
void NewDocumentDialog::selectSocial(const QString& id) {
    m_kinds->setCurrentRow(2);
    m_socialSize->setCurrentIndex(std::max(0, m_socialSize->findData(id)));
}
void NewDocumentDialog::selectCollage(const QString& id) {
    m_kinds->setCurrentRow(1);
    m_collageSize->setCurrentIndex(std::max(0, m_collageSize->findData(id)));
}
void NewDocumentDialog::selectPhotoDecor(const QString& path) {
    m_kinds->setCurrentRow(0);
    m_photo->setText(path);
}
void NewDocumentDialog::selectCustom(QSizeF cm, int dpi, double bleed, int pages) {
    m_kinds->setCurrentRow(4);
    m_customW->setValue(cm.width());
    m_customH->setValue(cm.height());
    m_customDpi->setValue(dpi);
    m_customBleed->setValue(bleed);
    m_customPages->setValue(pages);
}

Document NewDocumentDialog::document() const {
    Document d;
    switch (m_kinds->currentRow()) {
        case 0: {
            d.settings.kind = DocKind::PhotoDecor;
            QImageReader r(m_photo->text());
            r.setAutoTransform(true);
            QSize px = r.size();
            if (r.transformation() & QImageIOHandler::TransformationRotate90) px.transpose();
            if (!px.isValid()) px = QSize(3600, 2400);
            d.settings.pageSizeMm = QSizeF(pxToMm(px.width(), 300), pxToMm(px.height(), 300));
            Page p = emptyPage();
            Element base;
            base.id = "base";
            base.kind = ElementKind::Image;
            base.rectMm = QRectF(QPointF(0, 0), d.settings.pageSizeMm);
            ImageElement ie;
            ie.path = m_photo->text();
            base.data = ie;
            p.elements << base;
            d.pages << p;
            break;
        }
        case 1: {
            d.settings.kind = DocKind::Collage;
            const QString id = m_collageSize->currentData().toString();
            d.settings.bleedMm = 3;
            if (id == "collage-30x30") d.settings.pageSizeMm = QSizeF(300, 300);
            else if (id == "collage-20x30-p") d.settings.pageSizeMm = QSizeF(200, 300);
            else if (id == "collage-20x30-l") d.settings.pageSizeMm = QSizeF(300, 200);
            else
                for (const auto& p : sizePresets())
                    if (p.id == id) d.settings.pageSizeMm = p.pageMm;
            d.pages << emptyPage();
            break;
        }
        case 2: {
            d.settings.kind = DocKind::Social;
            for (const auto& p : sizePresets())
                if (p.id == m_socialSize->currentData().toString()) d.settings.pageSizeMm = p.pageMm;
            d.settings.bleedMm = 0;
            d.pages << emptyPage();
            break;
        }
        case 3: {
            d.settings.kind = DocKind::Album;
            const QString size = m_albumSize->currentData().toString();
            QSizeF s = size == "30x40" ? QSizeF(300, 400) : size == "25x35" ? QSizeF(250, 350) : QSizeF(250, 300);
            if (!m_portrait->isChecked()) s.transpose();
            d.settings.pageSizeMm = s;
            d.settings.spread = m_spread->isChecked();
            d.settings.bleedMm = 3;
            for (int i = 0; i < m_albumPages->value(); ++i) d.pages << emptyPage();
            break;
        }
        default: {
            d.settings.kind = DocKind::Collage;
            d.settings.pageSizeMm = QSizeF(m_customW->value() * 10, m_customH->value() * 10);
            d.settings.dpi = m_customDpi->value();
            d.settings.bleedMm = m_customBleed->value();
            for (int i = 0; i < m_customPages->value(); ++i) d.pages << emptyPage();
            break;
        }
    }
    return d;
}

// ---------------------------------------------------------------- CoupleInfoDialog
CoupleInfoDialog::CoupleInfoDialog(const CoupleInfo& c, QWidget* parent) : QDialog(parent) {
    setWindowTitle(QStringLiteral("Thông tin cặp đôi & thương hiệu"));
    auto* f = new QFormLayout(this);
    m_bride = new QLineEdit(c.bride);
    m_groom = new QLineEdit(c.groom);
    m_date = new QLineEdit(c.date);
    m_venue = new QLineEdit(c.venue);
    m_date->setPlaceholderText("12.12.2026");
    f->addRow(QStringLiteral("Tên cô dâu"), m_bride);
    f->addRow(QStringLiteral("Tên chú rể"), m_groom);
    f->addRow(QStringLiteral("Ngày cưới"), m_date);
    f->addRow(QStringLiteral("Địa điểm"), m_venue);
    m_studio = new QLineEdit(c.studio);
    m_studio->setObjectName("studioEdit");
    m_set = new QLineEdit(c.brandSet);
    m_set->setObjectName("setEdit");
    f->addRow(new QLabel(QStringLiteral("<b>Thương hiệu</b> (để trống để ẩn dòng thương hiệu)")));
    f->addRow(QStringLiteral("Studio"), m_studio);
    f->addRow(QStringLiteral("Phim trường"), m_set);
    f->addRow(new QLabel(QStringLiteral("Mọi chữ có {{bride}}, {{groom}}, {{date}}, {{venue}}, {{studio}}, {{set}} sẽ tự cập nhật.")));
    f->addRow(okCancel(this, QStringLiteral("Lưu")));
}

CoupleInfo CoupleInfoDialog::info() const {
    return {m_bride->text().trimmed(), m_groom->text().trimmed(), m_date->text().trimmed(), m_venue->text().trimmed(),
            m_studio->text().trimmed(), m_set->text().trimmed()};
}

// ---------------------------------------------------------------- LogoDialog
LogoDialog::LogoDialog(const LogoSettings& s, QWidget* parent) : QDialog(parent) {
    setWindowTitle(QStringLiteral("Logo studio"));
    auto* f = new QFormLayout(this);
    m_enabled = new QCheckBox(QStringLiteral("Gắn logo lên thiết kế"));
    m_enabled->setChecked(s.enabled);
    m_path = new QLineEdit(s.path.isEmpty() ? QSettings().value("logo/path").toString() : s.path);
    auto* browse = new QPushButton(QStringLiteral("Chọn logo…"));
    m_pos = new QComboBox;
    m_pos->addItem(QStringLiteral("Góc dưới phải"), QPointF(0.88, 0.93));
    m_pos->addItem(QStringLiteral("Góc dưới trái"), QPointF(0.12, 0.93));
    m_pos->addItem(QStringLiteral("Giữa dưới"), QPointF(0.5, 0.93));
    m_pos->addItem(QStringLiteral("Góc trên phải"), QPointF(0.88, 0.07));
    m_pos->addItem(QStringLiteral("Góc trên trái"), QPointF(0.12, 0.07));
    m_width = new QDoubleSpinBox;
    m_width->setRange(5, 300);
    m_width->setSuffix(" mm");
    m_width->setValue(s.widthMm);
    m_opacity = new QDoubleSpinBox;
    m_opacity->setRange(5, 100);
    m_opacity->setSuffix(" %");
    m_opacity->setValue(s.opacity * 100);
    f->addRow(m_enabled);
    f->addRow(QStringLiteral("Tệp logo (PNG/SVG)"), m_path);
    f->addRow(browse);
    f->addRow(QStringLiteral("Vị trí"), m_pos);
    f->addRow(QStringLiteral("Bề rộng"), m_width);
    f->addRow(QStringLiteral("Độ đậm"), m_opacity);
    f->addRow(okCancel(this, QStringLiteral("Lưu")));
    connect(browse, &QPushButton::clicked, this, [this] {
        const QString p = QFileDialog::getOpenFileName(this, QStringLiteral("Chọn logo"), QString(), QStringLiteral("Logo (*.png *.svg)"));
        if (!p.isEmpty()) { m_path->setText(p); m_enabled->setChecked(true); QSettings().setValue("logo/path", p); }
    });
}

LogoSettings LogoDialog::settings() const {
    LogoSettings s;
    s.enabled = m_enabled->isChecked() && !m_path->text().isEmpty();
    s.path = m_path->text();
    s.posNorm = m_pos->currentData().toPointF();
    s.widthMm = m_width->value();
    s.opacity = m_opacity->value() / 100.0;
    return s;
}

// ---------------------------------------------------------------- ExportDialog
ExportDialog::ExportDialog(const Document& d, int current, QWidget* parent) : QDialog(parent), m_doc(d), m_current(current) {
    setWindowTitle(QStringLiteral("Xuất file"));
    const ExportSettings def = defaultExportSettings(d.settings.kind);
    auto* f = new QFormLayout(this);
    m_format = new QComboBox;
    m_format->setObjectName("formatBox");
    m_format->addItem("JPEG", int(ExportFormat::Jpeg));
    m_format->addItem("PNG", int(ExportFormat::Png));
    m_format->addItem("TIFF 8-bit", int(ExportFormat::Tiff8));
    m_format->addItem("TIFF 16-bit", int(ExportFormat::Tiff16));
    m_format->addItem(QStringLiteral("PDF (in album)"), int(ExportFormat::Pdf));
    m_quality = new QSpinBox;
    m_quality->setRange(60, 100);
    m_quality->setValue(def.jpegQuality);
    m_color = new QComboBox;
    m_color->setObjectName("colorBox");
    m_color->addItem(QStringLiteral("Theo ảnh gốc"), int(ColorTarget::Source));
    m_color->addItem("sRGB", int(ColorTarget::SRgb));
    m_color->addItem("Adobe RGB (1998)", int(ColorTarget::AdobeRgb));
    m_color->addItem(QStringLiteral("Chọn file ICC…"), int(ColorTarget::CustomIcc));
    m_color->setCurrentIndex(m_color->findData(int(def.color)));
    m_scale = new QComboBox;
    m_scale->addItem(QStringLiteral("×1"), 1.0);
    m_scale->addItem(QStringLiteral("×2 (nét hơn)"), 2.0);
    m_scale->setEnabled(d.settings.kind == DocKind::Social);
    m_bleed = new QCheckBox(QStringLiteral("Có lề xén (%1 mm)").arg(d.settings.bleedMm));
    m_bleed->setChecked(def.includeBleed && d.settings.bleedMm > 0);
    m_bleed->setEnabled(d.settings.bleedMm > 0);
    m_pages = new QComboBox;
    m_pages->addItems({QStringLiteral("Tất cả trang"), QStringLiteral("Trang hiện tại"), QStringLiteral("Khoảng trang")});
    m_range = new QLineEdit;
    m_range->setPlaceholderText(QStringLiteral("ví dụ: 1-3, 5"));
    m_dir = new QLineEdit(QSettings().value("export/dir", QStandardPaths::writableLocation(QStandardPaths::PicturesLocation)).toString());
    auto* browse = new QPushButton(QStringLiteral("Chọn thư mục…"));
    m_pattern = new QLineEdit(def.namePattern);
    m_pattern->setToolTip(QStringLiteral("{name} tên thiết kế, {page} số trang, {page:02} số trang 2 chữ số, {date} ngày, {bride}, {groom}"));
    m_preview = new QLabel;
    f->addRow(QStringLiteral("Định dạng"), m_format);
    f->addRow(QStringLiteral("Chất lượng JPEG"), m_quality);
    f->addRow(QStringLiteral("Hệ màu"), m_color);
    f->addRow(QStringLiteral("Kích thước"), m_scale);
    f->addRow(m_bleed);
    f->addRow(QStringLiteral("Trang"), m_pages);
    f->addRow(QString(), m_range);
    auto* dirRow = new QHBoxLayout;
    dirRow->addWidget(m_dir, 1);
    dirRow->addWidget(browse);
    f->addRow(QStringLiteral("Thư mục"), dirRow);
    f->addRow(QStringLiteral("Tên file"), m_pattern);
    f->addRow(QStringLiteral("Ví dụ"), m_preview);
    f->addRow(okCancel(this, QStringLiteral("Xuất")));
    connect(browse, &QPushButton::clicked, this, [this] {
        const QString dir = QFileDialog::getExistingDirectory(this, QStringLiteral("Thư mục xuất"), m_dir->text());
        if (!dir.isEmpty()) m_dir->setText(dir);
    });
    connect(m_color, qOverload<int>(&QComboBox::activated), this, [this] {
        if (ColorTarget(m_color->currentData().toInt()) != ColorTarget::CustomIcc) return;
        m_icc = QFileDialog::getOpenFileName(this, QStringLiteral("Chọn profile ICC"), QString(), QStringLiteral("ICC (*.icc *.icm)"));
        if (m_icc.isEmpty()) m_color->setCurrentIndex(m_color->findData(int(ColorTarget::AdobeRgb)));
    });
    connect(m_pattern, &QLineEdit::textChanged, this, &ExportDialog::updatePreview);
    connect(m_format, qOverload<int>(&QComboBox::currentIndexChanged), this, &ExportDialog::updatePreview);
    connect(this, &QDialog::accepted, this, [this] { QSettings().setValue("export/dir", m_dir->text()); });
    updatePreview();
}

BatchExportDialog::BatchExportDialog(const QStringList& designs, QWidget* parent) : QDialog(parent) {
    setWindowTitle(QStringLiteral("Xuất nhiều thiết kế"));
    setAcceptDrops(true);
    resize(620, 520);
    auto* v = new QVBoxLayout(this);
    v->setSpacing(10);
    auto* lead = new QLabel(QStringLiteral("Mỗi thiết kế xuất toàn bộ trang theo cài đặt của loại đó (album: Adobe RGB có lề xén, mạng xã hội: sRGB). Kéo tệp .nidesign hoặc cả thư mục vào đây."));
    lead->setWordWrap(true);
    v->addWidget(lead);
    m_list = new QListWidget;
    m_list->setObjectName("batchList");
    m_list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    v->addWidget(m_list, 1);
    auto* row = new QHBoxLayout;
    auto* addFiles = new QPushButton(QStringLiteral("Thêm thiết kế…"));
    auto* addDir = new QPushButton(QStringLiteral("Thêm thư mục…"));
    auto* remove = new QPushButton(QStringLiteral("Bỏ khỏi danh sách"));
    remove->setObjectName("batchRemove");
    m_count = new QLabel;
    row->addWidget(addFiles);
    row->addWidget(addDir);
    row->addWidget(remove);
    row->addStretch();
    row->addWidget(m_count);
    v->addLayout(row);
    auto* f = new QFormLayout;
    m_format = new QComboBox;
    m_format->setObjectName("batchFormat");
    m_format->addItem(QStringLiteral("Theo loại thiết kế (JPEG)"), -1);
    m_format->addItem("JPEG", int(ExportFormat::Jpeg));
    m_format->addItem("PNG", int(ExportFormat::Png));
    m_format->addItem("TIFF 8-bit", int(ExportFormat::Tiff8));
    m_format->addItem("TIFF 16-bit", int(ExportFormat::Tiff16));
    m_format->addItem(QStringLiteral("PDF (in album)"), int(ExportFormat::Pdf));
    f->addRow(QStringLiteral("Định dạng"), m_format);
    m_dir = new QLineEdit(QSettings().value("export/dir", QStandardPaths::writableLocation(QStandardPaths::PicturesLocation)).toString());
    m_dir->setObjectName("batchDir");
    auto* browse = new QPushButton(QStringLiteral("Chọn thư mục…"));
    auto* dirRow = new QHBoxLayout;
    dirRow->addWidget(m_dir, 1);
    dirRow->addWidget(browse);
    f->addRow(QStringLiteral("Thư mục xuất"), dirRow);
    v->addLayout(f);
    auto* bb = okCancel(this, QStringLiteral("Xuất tất cả"));
    m_start = bb->button(QDialogButtonBox::Ok);
    m_start->setObjectName("batchStart");
    m_start->setProperty("primary", true);
    v->addWidget(bb);
    connect(addFiles, &QPushButton::clicked, this, [this] {
        addDesigns(QFileDialog::getOpenFileNames(this, QStringLiteral("Chọn thiết kế"), QSettings().value("lastDesignDir").toString(),
                                                 QStringLiteral("Thiết kế NI Editor (*.nidesign)")));
    });
    connect(addDir, &QPushButton::clicked, this, [this] {
        const QString d = QFileDialog::getExistingDirectory(this, QStringLiteral("Thư mục chứa thiết kế"), QSettings().value("lastDesignDir").toString());
        if (!d.isEmpty()) addDesigns({d});
    });
    connect(remove, &QPushButton::clicked, this, [this] {
        qDeleteAll(m_list->selectedItems());
        refresh();
    });
    connect(browse, &QPushButton::clicked, this, [this] {
        const QString dir = QFileDialog::getExistingDirectory(this, QStringLiteral("Thư mục xuất"), m_dir->text());
        if (!dir.isEmpty()) m_dir->setText(dir);
    });
    connect(m_dir, &QLineEdit::textChanged, this, &BatchExportDialog::refresh);
    connect(this, &QDialog::accepted, this, [this] { QSettings().setValue("export/dir", m_dir->text()); });
    addDesigns(designs);
    refresh();
}

void BatchExportDialog::addDesigns(const QStringList& paths) {
    const QStringList have = designs();
    QStringList add;
    auto take = [&](const QString& p) {
        const QString c = QFileInfo(p).absoluteFilePath();
        if (c.endsWith(".nidesign", Qt::CaseInsensitive) && QFileInfo(c).isFile() && !have.contains(c) && !add.contains(c)) add << c;
    };
    for (const QString& p : paths) {
        if (QFileInfo(p).isDir()) {
            QDirIterator it(p, {QStringLiteral("*.nidesign")}, QDir::Files, QDirIterator::Subdirectories);
            QStringList inside;
            while (it.hasNext()) inside << it.next();
            inside.sort();
            for (const QString& f : inside) take(f);
        } else {
            take(p);
        }
    }
    for (const QString& f : add) {
        auto* it = new QListWidgetItem(QFileInfo(f).completeBaseName());
        it->setData(Qt::UserRole, f);
        it->setToolTip(f);
        m_list->addItem(it);
    }
    if (!add.isEmpty()) QSettings().setValue("lastDesignDir", QFileInfo(add.last()).absolutePath());
    refresh();
}

QStringList BatchExportDialog::designs() const {
    QStringList out;
    for (int i = 0; i < m_list->count(); ++i) out << m_list->item(i)->data(Qt::UserRole).toString();
    return out;
}

std::optional<ExportFormat> BatchExportDialog::format() const {
    const int v = m_format->currentData().toInt();
    if (v < 0) return std::nullopt;
    return ExportFormat(v);
}

QString BatchExportDialog::outputDir() const { return m_dir->text().trimmed(); }

void BatchExportDialog::refresh() {
    m_count->setText(QStringLiteral("%1 thiết kế").arg(m_list->count()));
    m_start->setEnabled(m_list->count() > 0 && !outputDir().isEmpty());
}

bool BatchExportDialog::handleMime(const QMimeData* mime) {
    if (!mime || !mime->hasUrls()) return false;
    QStringList paths;
    for (const QUrl& u : mime->urls())
        if (u.isLocalFile()) paths << u.toLocalFile();
    const int before = m_list->count();
    addDesigns(paths);
    return m_list->count() > before;
}

void BatchExportDialog::dragEnterEvent(QDragEnterEvent* e) {
    if (e->mimeData()->hasUrls()) e->acceptProposedAction();
}

void BatchExportDialog::dropEvent(QDropEvent* e) {
    if (handleMime(e->mimeData())) e->acceptProposedAction();
}

void ExportDialog::updatePreview() {
    const auto fmt = ExportFormat(m_format->currentData().toInt());
    m_quality->setEnabled(fmt == ExportFormat::Jpeg);
    if (fmt == ExportFormat::Pdf) {
        m_color->setCurrentIndex(m_color->findData(int(ColorTarget::SRgb)));
        m_color->setToolTip(QStringLiteral("PDF luôn xuất theo sRGB để nhà in đọc đúng màu. Dùng TIFF/JPEG nếu cần Adobe RGB."));
    } else {
        m_color->setToolTip(QString());
    }
    m_color->setEnabled(fmt != ExportFormat::Pdf);
    const QString ext = fmt == ExportFormat::Jpeg ? "jpg" : fmt == ExportFormat::Png ? "png" : fmt == ExportFormat::Pdf ? "pdf" : "tif";
    m_preview->setText(expandName(m_pattern->text(), m_doc, std::max(0, m_current)) + "." + ext);
}

ExportSettings ExportDialog::settings() const {
    ExportSettings s;
    s.format = ExportFormat(m_format->currentData().toInt());
    s.jpegQuality = m_quality->value();
    s.color = s.format == ExportFormat::Pdf ? ColorTarget::SRgb : ColorTarget(m_color->currentData().toInt());
    s.iccPath = m_icc;
    s.scale = m_scale->isEnabled() ? m_scale->currentData().toDouble() : 1.0;
    s.includeBleed = m_bleed->isChecked();
    s.outputDir = m_dir->text();
    s.namePattern = m_pattern->text().isEmpty() ? QStringLiteral("{name}_{page:02}") : m_pattern->text();
    if (m_pages->currentIndex() == 1) s.pages = {m_current};
    if (m_pages->currentIndex() == 2)
        for (const QString& part : m_range->text().split(',', Qt::SkipEmptyParts)) {
            const QStringList ab = part.trimmed().split('-');
            const int a = ab.value(0).toInt(), b = ab.size() > 1 ? ab.value(1).toInt() : a;
            for (int i = a; i <= b && i > 0; ++i) s.pages << i - 1;
        }
    return s;
}

// ---------------------------------------------------------------- RelinkDialog
RelinkDialog::RelinkDialog(DocumentModel* model, QWidget* parent) : QDialog(parent), m_model(model) {
    setObjectName("relinkDialog");
    setWindowTitle(QStringLiteral("Liên kết lại ảnh"));
    resize(620, 360);
    auto* lay = new QVBoxLayout(this);
    lay->addWidget(new QLabel(QStringLiteral("Không tìm thấy các ảnh sau (có thể đã bị di chuyển hoặc ổ NAS chưa kết nối). "
                                             "Chọn một ảnh và bấm “Tìm…” — các ảnh cùng thư mục sẽ được liên kết lại tự động.")));
    m_list = new QListWidget;
    lay->addWidget(m_list, 1);
    auto* row = new QHBoxLayout;
    auto* find = new QPushButton(QStringLiteral("Tìm…"));
    auto* close = new QPushButton(QStringLiteral("Đóng"));
    row->addStretch(1);
    row->addWidget(find);
    row->addWidget(close);
    lay->addLayout(row);
    connect(close, &QPushButton::clicked, this, &QDialog::accept);
    connect(find, &QPushButton::clicked, this, [this] {
        auto* it = m_list->currentItem();
        if (!it) it = m_list->item(0);
        if (!it) return;
        const QString old = it->text();
        const QString f = QFileDialog::getOpenFileName(this, QStringLiteral("Tìm %1").arg(QFileInfo(old).fileName()), QString(),
                                                       QStringLiteral("Ảnh (*.jpg *.jpeg *.png *.tif *.tiff)"));
        if (f.isEmpty()) return;
        m_model->editDocument([&](Document& d) { relinkImage(d, old, f); }, QStringLiteral("Liên kết lại ảnh"));
        refresh();
        if (m_list->count() == 0) accept();
    });
    refresh();
}

void RelinkDialog::refresh() {
    m_list->clear();
    m_list->addItems(missingImages(m_model->doc()));
}

}  // namespace ni
