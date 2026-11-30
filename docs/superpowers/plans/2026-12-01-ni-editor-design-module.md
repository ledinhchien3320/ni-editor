# NI Editor — Giai đoạn 1 (Thiết kế) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build the design module of NI Editor as a standalone desktop app: wedding text decor on photos, collages/BTS, social posts and album spreads from a large built-in template library, with free text placement, free cropping, bundled Vietnamese-capable fonts and print-quality export.

**Architecture:** A UI-free core library (`ni_core`, Qt Gui/Svg + OpenCV + libtiff) holds the document model, crop math, template engine, renderer and exporter; it is fully unit-tested headless. A Qt Widgets UI library (`ni_ui`) puts a `QGraphicsView` canvas, panels and dialogs on top of a `DocumentModel` whose every edit goes through one undoable page-snapshot command. Assets (fonts, templates, SVG decorations, face model) are generated or fetched by Python scripts in `tools/` and validated by tests.

**Tech Stack:** C++17, Qt ≥ 6.4 (Core, Gui, Widgets, Svg, Test), OpenCV ≥ 4.6 (dnn, objdetect — YuNet face detector), libtiff, CMake ≥ 3.21, Python 3 + fontTools for asset scripts, Inno Setup (Windows installer), macdeployqt (macOS dmg), GitHub Actions for Windows/macOS builds.

**Spec:** `docs/superpowers/specs/2026-11-30-ni-editor-design.md` (sections 1–7, 10–13 apply; sections 8–9 are out of scope for this plan).

## Global Constraints

- App name shown everywhere: **NI Editor**. QSettings organization `Namitaly`, application `NI Editor`.
- All UI text in Vietnamese (written directly in `tr()` source strings).
- Platforms: Windows 10/11 (first), macOS Apple Silicon. Code must compile with Qt 6.4 (Linux dev box) and Qt 6.5 LTS (CI).
- Never modify, re-save or move an original image. Designs only link to originals by path.
- Export renders from the original files at target resolution; each image is compressed exactly once.
- Export formats: JPEG (quality selectable), PNG, TIFF 8-bit, TIFF 16-bit, PDF (fonts embedded, bleed). Color targets: sRGB, Adobe RGB (1998), custom ICC, or source profile.
- Print defaults (no printer requirements given): bleed **3 mm**, **300 DPI**, **Adobe RGB** for album/collage/photo-decor print exports; **sRGB** for social exports.
- Effective-resolution warning: ≥ 300 DPI OK, 200–300 yellow, < 200 red.
- Album presets: **25×30 cm** and **30×40 cm**, portrait and landscape, single page and spread (spread = 2 × page width). Plus custom size in cm.
- Social presets: 1:1 = 1080×1080, 4:5 = 1080×1350, 9:16 = 1080×1920 px; optional ×2 export.
- Template library minimums: **120** text decor, **100** collage/BTS (1–9 images), **60** social, **80** album pages (single and spread). Templates use normalized coordinates so they adapt to any size.
- Fonts: only fonts whose license permits commercial use and bundling (SIL OFL / Apache), and only fonts that contain every glyph of `kVietnameseSample` (Task 6). Categories: `script` (viết tay/thư pháp), `serif` (có chân sang trọng), `sans` (hiện đại), `display` (trang trí).
- All templates, SVG decorations and presets are original work; nothing copied from Capture One, Canva, Xingtu or others.
- GPU floor GTX 1650 (4 GB): the canvas only ever draws proxies with long edge ≤ 2560 px; full-resolution images are loaded only during export, one page at a time.
- Text editing: free position, free size (corner handles scale, side handles change box width), rotation handle, snapping guides (Alt disables), arrow-key nudge 0.5 mm (Shift: 5 mm), numeric fields, z-order, lock, hide, group.
- Cropping: auto-fill with face-aware focus is only the initial suggestion; the user can pan/zoom/rotate inside the frame, double-click to see the whole original, use a crop tool (free or 1:1, 4:5, 2:3, 3:4, 16:9, 9:16, frame ratio, custom) with rule-of-thirds grid, flip H/V and straighten, and resize the frame itself. Crop is non-destructive.
- Couple info (bride, groom, date, venue) entered once fills `{{bride}}`, `{{groom}}`, `{{date}}`, `{{venue}}` in every text; per-text override by editing the text.

## Review Focus

1. **Camera JPEGs with EXIF rotation** — a portrait photo must appear upright in canvas and export (Task 4, `test_exifOrientationApplied`).
2. **Linked image moved, renamed or NAS offline** — the project still opens, missing images show a placeholder, the user can relink (one relink fixes all siblings in the same folder), and export stops with a Vietnamese message listing the missing files instead of exporting blank frames (Task 2 `test_relinkSiblings`, Task 8 `test_exportRefusesMissingImages`).
3. **Images tagged Adobe RGB, CMYK JPEGs, or untagged images** — colors converted correctly into the export target; untagged treated as sRGB; CMYK converted, never shown inverted (Task 4 `test_cmykAndUntaggedConverted`, Task 8 `test_adobeRgbSourceConvertedToSrgb`).
4. **Vietnamese text pasted in decomposed form (NFD)** — diacritics stack correctly because text is normalized to NFC on input (Task 7 `test_nfdNormalizedToNfc`).
5. **Export into a folder that already has files with the same names** — never overwrite silently; append `_1`, `_2`… (Task 8 `test_neverOverwrites`).

---

## File Structure

```
ni-editor/
  CMakeLists.txt                    root build; options NI_BUILD_TESTS
  src/core/CMakeLists.txt           static lib ni_core (no Widgets)
  src/core/units.{h,cpp}            mm/px/pt conversion, presets
  src/core/document.{h,cpp}         data model structs
  src/core/document_json.{h,cpp}    .nidesign load/save, relink
  src/core/crop.{h,cpp}             CropState math, effective DPI
  src/core/image_source.{h,cpp}     ImageProvider: load, proxies, cache, color
  src/core/display_profile.{h,cpp}  monitor ICC lookup
  src/core/font_library.{h,cpp}     bundled/user fonts, favorites, coverage
  src/core/text_vars.{h,cpp}        {{vars}}, NFC normalization
  src/core/renderer.{h,cpp}         page -> QImage
  src/core/tiff_writer.{h,cpp}      libtiff 8/16-bit + ICC
  src/core/exporter.{h,cpp}         formats, naming, batch
  src/core/template.{h,cpp}         schema, library, apply, save-as-template
  src/core/face_detector.{h,cpp}    YuNet wrapper, focus point
  src/core/auto_layout.{h,cpp}      album auto-fill
  src/core/snapping.{h,cpp}         snap math
  src/core/document_model.{h,cpp}   QObject wrapper + EditPageCommand
  src/ui/CMakeLists.txt             static lib ni_ui
  src/ui/canvas_view.{h,cpp}        QGraphicsView/Scene, selection, keys
  src/ui/canvas_items.{h,cpp}       FrameItem, TextItem, DecorationItem, handles
  src/ui/crop_tool.{h,cpp}          crop dialog
  src/ui/properties_panel.{h,cpp}   element properties, text style
  src/ui/font_picker.{h,cpp}        font list widget
  src/ui/template_browser.{h,cpp}   template grid with thumbnails
  src/ui/page_strip.{h,cpp}         album pages
  src/ui/dialogs.{h,cpp}            NewDocumentDialog, CoupleInfoDialog, ExportDialog
  src/ui/main_window.{h,cpp}
  src/app/main.cpp                  ni-editor executable; --render-template-sheet
  assets/fonts/…, assets/fonts/manifest.json
  assets/templates/{text,collage,social,album}/*.json
  assets/decorations/*.svg, assets/textures/*.jpg
  assets/models/face_detection_yunet_2023mar.onnx
  tools/fetch_fonts.py, tools/font_candidates.json
  tools/generate_decorations.py, tools/generate_textures.py, tools/generate_templates.py
  tests/CMakeLists.txt, tests/test_*.cpp, tests/data/
  packaging/windows/ni-editor.iss, packaging/macos/make_dmg.sh
  .github/workflows/build.yml
```

Build and test commands used by every task (Linux dev box):

```bash
cmake -S . -B build -DNI_BUILD_TESTS=ON && cmake --build build -j
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure -R <TestName>
```

---

### Task 1: Project skeleton, units and size presets

**Files:**
- Create: `CMakeLists.txt`, `src/core/CMakeLists.txt`, `src/ui/CMakeLists.txt`, `src/app/main.cpp`, `src/core/units.{h,cpp}`, `tests/CMakeLists.txt`, `tests/test_units.cpp`, `.gitignore`

**Interfaces:**
- Produces (namespace `ni`, `units.h`):
  - `double mmToPx(double mm, int dpi)`, `double pxToMm(double px, int dpi)`, `double ptToMm(double pt)` (1 pt = 25.4/72 mm)
  - `enum class DocKind { PhotoDecor, Collage, Social, Album };`
  - `struct SizePreset { QString id; QString label; DocKind kind; QSizeF pageMm; bool spread; double bleedMm; };`
  - `QVector<SizePreset> sizePresets()` — ids: `album-25x30-p`, `album-25x30-l`, `album-30x40-p`, `album-30x40-l` (each `spread=true`, bleed 3), `social-1x1`, `social-4x5`, `social-9x16` (bleed 0, mm derived from px at 300 DPI), `collage-a4-p`, `collage-a4-l` (bleed 3).
  - CMake helper `ni_add_test(<name>)` building `tests/<name>.cpp` linked to `ni_core` (and `ni_ui` when the test file name starts with `test_ui_`), registered with CTest.

- [ ] **Step 1: Write the failing test** `tests/test_units.cpp` (`class TestUnits : public QObject`)

```cpp
void test_mmPxRoundTrip() { QCOMPARE(qRound(ni::mmToPx(25.4, 300)), 300); QCOMPARE(ni::pxToMm(300, 300), 25.4); }
void test_albumPresets() {
  auto p = findPreset("album-30x40-p");           // helper in test: search sizePresets() by id
  QCOMPARE(p.pageMm, QSizeF(300, 400)); QVERIFY(p.spread); QCOMPARE(p.bleedMm, 3.0);
  QCOMPARE(findPreset("album-25x30-l").pageMm, QSizeF(300, 250));
}
void test_socialPresetPixels() {
  auto p = findPreset("social-4x5");
  QCOMPARE(qRound(ni::mmToPx(p.pageMm.width(), 300)), 1080);
  QCOMPARE(qRound(ni::mmToPx(p.pageMm.height(), 300)), 1350);
  QCOMPARE(p.bleedMm, 0.0);
}
```

- [ ] **Step 2: Run** — `ctest -R test_units` → FAIL (does not compile / undefined symbols).
- [ ] **Step 3: Implement** root CMake (C++17, `find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Widgets Svg Test)`, `find_package(OpenCV 4.6 REQUIRED COMPONENTS core imgproc dnn objdetect)`, `find_package(TIFF REQUIRED)`, `AUTOMOC ON`), `units.{h,cpp}`, `src/app/main.cpp` showing an empty `QMainWindow` titled "NI Editor". Install `qt6-base-dev qt6-svg-dev qt6-image-formats-plugins libopencv-dev libtiff-dev` on the dev box if missing.
- [ ] **Step 4: Run** — `ctest -R test_units` → PASS; `QT_QPA_PLATFORM=offscreen timeout 3 ./build/src/app/ni-editor; test $? -eq 124` (app stays open).
- [ ] **Step 5: Commit** — `git add -A && git commit -m "feat: project skeleton, units and size presets"`

---

### Task 2: Document model and `.nidesign` files

**Files:**
- Create: `src/core/document.{h,cpp}`, `src/core/document_json.{h,cpp}`, `tests/test_document.cpp`

**Interfaces:**
- Consumes: `DocKind` (Task 1).
- Produces (`document.h`):
```cpp
struct CropState { double scale = 1.0; QPointF center{0.5, 0.5}; double rotationDeg = 0; bool flipH = false, flipV = false; bool userAdjusted = false; };
struct ImageElement { QString path; CropState crop; double cornerRadiusMm = 0; double borderMm = 0; QColor borderColor = Qt::white; };
struct TextStyle { QString family; QString styleName; double sizePt = 24; QColor color = Qt::black; double letterSpacingPct = 0; double lineHeight = 1.2;
                   Qt::Alignment align = Qt::AlignHCenter; bool uppercase = false; bool shadow = false; QColor shadowColor{0,0,0,128};
                   double shadowBlurMm = 1.0; QPointF shadowOffsetMm{0.5, 0.5}; bool outline = false; QColor outlineColor = Qt::white; double outlineWidthMm = 0.3; };
struct TextElement { QString text; TextStyle style; };
struct DecorationElement { QString svgId; QColor tint; };
enum class ElementKind { Image, Text, Decoration };
struct Element { QString id; ElementKind kind; QRectF rectMm; double rotationDeg = 0; double opacity = 1; bool locked = false, hidden = false; QString groupId;
                 std::variant<ImageElement, TextElement, DecorationElement> data; };
struct Background { enum Kind { Color, BlurredImage, Texture } kind = Color; QColor color = Qt::white; QString imagePath; QString textureId; double blurRadiusMm = 8; };
struct Page { QString id; Background background; QVector<Element> elements; };   // z-order = index (0 = bottom)
struct DocSettings { DocKind kind = DocKind::Collage; QSizeF pageSizeMm; bool spread = false; double bleedMm = 0; double safeMarginMm = 5; int dpi = 300; };
struct CoupleInfo { QString bride, groom, date, venue; };
struct LogoSettings { bool enabled = false; QString path; QPointF posNorm{0.9, 0.92}; double widthMm = 30; double opacity = 0.8; };
struct Document { DocSettings settings; QVector<Page> pages; CoupleInfo couple; LogoSettings logo; QString filePath;
                  QSizeF canvasSizeMm() const;           // spread ? 2*w : w, h
                  Element* findElement(int page, const QString& id); };
QString newId();   // QUuid without braces
```
- Produces (`document_json.h`): `QJsonObject toJson(const Document&)`, `std::optional<Document> fromJson(const QJsonObject&, QString* error)`, `bool saveDocument(Document&, const QString& path, QString* error)`, `std::optional<Document> loadDocument(const QString& path, QString* error)`, `QStringList missingImages(const Document&)`, `int relinkImage(Document&, const QString& oldPath, const QString& newPath)` (returns number of paths fixed). File has `"format": "nidesign", "version": 1`; every image path stored as `{"abs": ..., "rel": ...}` (rel to the .nidesign folder); load resolves abs → rel → keeps abs as missing.

- [ ] **Step 1: Write failing tests** `tests/test_document.cpp`
  - `test_roundTrip`: build a document with 2 pages, one of each element kind with non-default fields (crop scale 1.7, rotation 12°, flipH, text style shadow on, group id); save to a `QTemporaryDir`, load, `QCOMPARE(toJson(loaded), toJson(original))`.
  - `test_spreadCanvasSize`: album 300×400 spread → `canvasSizeMm() == QSizeF(600, 400)`.
  - `test_relativePathFallback`: save doc + image in dir A, move whole dir to B, load → `missingImages(doc).isEmpty()` and path points into B.
  - `test_relinkSiblings` (Review Focus 2): 3 images in `old/`, delete `old/`, copy them to `new/`; `missingImages` has 3; `relinkImage(doc, old/a.jpg, new/a.jpg)` returns 3 and `missingImages` is empty.
  - `test_rejectsWrongFormat`: `fromJson({"format":"x"})` → `nullopt` and non-empty error.
- [ ] **Step 2: Run** `ctest -R test_document` → FAIL.
- [ ] **Step 3: Implement** the structs and JSON functions. Colors as `#AARRGGBB` strings; enums as lowercase strings. `relinkImage` replaces the exact old path, then for every other missing path whose directory equals the old directory, tries `newDir + fileName` and replaces it if that file exists.
- [ ] **Step 4: Run** → PASS.
- [ ] **Step 5: Commit** `feat: document model and .nidesign persistence`

---

### Task 3: Crop math and effective resolution

**Files:**
- Create: `src/core/crop.{h,cpp}`, `tests/test_crop.cpp`

**Interfaces:**
- Consumes: `CropState` (Task 2).
- Produces (`crop.h`):
  - `QTransform imageToFrame(const CropState&, QSize imagePx, QSizeF frameSize)` — maps image pixel coords to frame coords (any unit). Semantics: `scale = 1.0` is the smallest uniform scale at which the *unrotated* image covers the frame; `center` is the normalized image point placed at the frame center; rotation about frame center; flips applied in image space.
  - `CropState clampCrop(CropState, QSize imagePx, QSizeF frameSize)` — raises scale to the minimum that keeps the frame fully covered at the current rotation, then moves `center` so all four frame corners map inside the image.
  - `CropState autoFill(QSize imagePx, QSizeF frameSize, QPointF focusNorm)` — scale 1, center as close to `focusNorm` as clamping allows.
  - `QPolygonF visibleSourcePolygon(const CropState&, QSize imagePx, QSizeF frameSize)` — frame outline in image px.
  - `double effectiveDpi(const CropState&, QSize imagePx, QSizeF frameMm)` — image px per inch of frame along the limiting axis.
  - `enum class ResolutionLevel { Ok, Warn, Bad }; ResolutionLevel resolutionLevel(double dpi)` — ≥300 Ok, ≥200 Warn, else Bad.
  - `CropState cropFromSourceRect(QRectF sourcePx, QSize imagePx, QSizeF frameSize, double rotationDeg, bool flipH, bool flipV)` — inverse used by the crop tool; frame aspect must equal sourceRect aspect.

- [ ] **Step 1: Write failing tests**
  - `test_coverAtScaleOne`: image 6000×4000, frame 100×100 → `visibleSourcePolygon` bounding rect == `QRectF(1000, 0, 4000, 4000)` (±0.5).
  - `test_clampKeepsFrameCovered`: center (0,0) scale 1 → clamped center == (1000+2000)/6000, 0.5 i.e. `(0.5, 0.5)` for this square case; then with scale 2, center (0,0) → polygon fully inside `QRectF(0,0,6000,4000)`.
  - `test_rotationRaisesScale`: frame 100×100, image 4000×4000, rotation 45°, scale 1 → clamped scale ≈ √2 (±0.01).
  - `test_flipMirrors`: flipH maps image point (0, y) to the right half of the frame.
  - `test_autoFillFocus`: image 4000×6000 (portrait), frame 100×100, focus (0.5, 0.2) → center.y ≈ 0.3333 (topmost allowed), x = 0.5.
  - `test_effectiveDpi`: image 3600×3600, frame 100×100 mm (3.937 in), scale 1 → ≈ 914; scale 4 → ≈ 228 → `Warn`; `resolutionLevel(199.9) == Bad`, `resolutionLevel(300) == Ok`.
  - `test_cropFromSourceRectRoundTrip`: for source rect (500, 300, 2000, 1500) on 6000×4000 into frame 200×150 → `visibleSourcePolygon(...)` bounding rect equals the source rect (±1 px).
- [ ] **Step 2: Run** → FAIL.
- [ ] **Step 3: Implement.** Clamp by iterating: compute required scale from the rotated frame's bounding extents in image space (`w|cosθ|+h|sinθ|`, `w|sinθ|+h|cosθ|`), then clamp center per axis in the rotated frame basis; a final check moves corners inside with at most 2 iterations.
- [ ] **Step 4: Run** → PASS.
- [ ] **Step 5: Commit** `feat: non-destructive crop math and effective DPI`

---

### Task 4: Image loading, proxies, color and display profile

**Files:**
- Create: `src/core/image_source.{h,cpp}`, `src/core/display_profile.{h,cpp}`, `tests/test_image_source.cpp`, `tests/data/` (generated in test setup, nothing binary committed except `tests/data/AdobeRGB1998.icc` produced via `QColorSpace(QColorSpace::AdobeRgb).iccProfile()`)

**Interfaces:**
- Produces (`image_source.h`):
```cpp
struct ImageInfo { QString path; QSize sizePx; bool exists = false; QColorSpace colorSpace; bool portrait() const; };
class ImageProvider {
public:
  explicit ImageProvider(QString cacheDir);               // proxies cached as JPEG q90 keyed by path+mtime+size
  ImageInfo info(const QString& path);                     // after EXIF orientation
  QImage proxy(const QString& path, int maxEdge = 2560);   // sRGB, EXIF applied, cached in memory (LRU 400 MB) and on disk
  QImage full(const QString& path, const QColorSpace& target, bool sixteenBit); // EXIF applied, converted to target
  void clearMemory();
};
QImage loadOriented(const QString& path, QString* error);  // QImageReader with setAutoTransform(true); CMYK -> RGB; untagged -> sRGB
```
- Produces (`display_profile.h`): `QColorSpace displayColorSpace()` — user override ICC path from QSettings key `display/iccPath` if set and valid; else Windows `GetICMProfileW` on the primary screen DC, macOS `CGDisplayCopyColorSpace(CGMainDisplayID())` ICC data; else sRGB. Canvas proxies are converted with it before drawing (Task 12).

- [ ] **Step 1: Write failing tests** (test images generated in `initTestCase` with QImage + a tiny EXIF writer helper in the test file that writes orientation tag 6 into a JPEG APP1 segment)
  - `test_exifOrientationApplied` (Review Focus 1): 400×200 JPEG with orientation 6 → `info().sizePx == QSize(200, 400)`, `portrait()` true, `proxy()` size 200×400, top-left pixel color matches what was the bottom-left of the stored data.
  - `test_proxyMaxEdge`: 6000×4000 PNG → `proxy(path, 2560).size() == QSize(2560, 1707)`; second call served from memory (measure < 50 ms).
  - `test_cmykAndUntaggedConverted` (Review Focus 3): a checked-in 8×8 CMYK JPEG fixture made with Pillow (`tests/data/cmyk_red.jpg`, pure red; generator snippet in `tests/data/SOURCES.md`) → proxy pixel hue within 15° of red, not cyan; untagged PNG → `info().colorSpace == QColorSpace::SRgb`.
  - `test_fullConvertsToTarget`: Adobe RGB tagged PNG of pure (0,255,0) → `full(path, sRGB, false)` pixel green channel 255 and red channel 0 (clipped), colorSpace sRGB.
  - `test_missingFile`: `info("/nope.jpg").exists == false`, `proxy` returns null image, no crash.
- [ ] **Step 2: Run** → FAIL.
- [ ] **Step 3: Implement.** Proxy decode uses `QImageReader::setScaledSize` when the format supports it (JPEG) to avoid full decode. Disk cache dir: `QStandardPaths::CacheLocation + "/proxies"`.
- [ ] **Step 4: Run** → PASS.
- [ ] **Step 5: Commit** `feat: image provider with EXIF, color conversion and proxy cache`

---

### Task 5: Fonts — fetch script, manifest and FontLibrary

**Files:**
- Create: `tools/font_candidates.json`, `tools/fetch_fonts.py`, `assets/fonts/manifest.json` (generated), `assets/fonts/<Family>/…` (generated, committed), `src/core/font_library.{h,cpp}`, `tests/test_fonts.cpp`

**Interfaces:**
- Produces: `assets/fonts/manifest.json` = `[{"family": "...", "category": "script|serif|sans|display", "files": ["Family/File.ttf"], "license": "OFL"|"Apache-2.0", "licenseFile": "Family/OFL.txt"}]`
- Produces (`font_library.h`):
```cpp
extern const QString kVietnameseSample;   // every precomposed Vietnamese letter, upper and lower case, plus "đĐ"
enum class FontCategory { Script, Serif, Sans, Display, User };
struct FontEntry { QString family; FontCategory category; bool bundled; };
class FontLibrary {
public:
  bool loadBundled(const QString& fontsDir, QString* error);       // reads manifest, QFontDatabase::addApplicationFont each file
  std::optional<FontEntry> importUserFont(const QString& ttfPath, QString* error); // copies into AppDataLocation/fonts, registers, rejects if !supportsVietnamese
  QVector<FontEntry> fonts(std::optional<FontCategory> filter = {}) const;
  static bool supportsVietnamese(const QString& family);           // QRawFont::supportsCharacter for every char of kVietnameseSample
  void setFavorite(const QString& family, bool); QStringList favorites() const;
  void markUsed(const QString& family); QStringList recent() const;  // max 10, most recent first; persisted in QSettings
};
```

- [ ] **Step 1: Write `tools/font_candidates.json`** with ≥ 90 Google Fonts families mapped to categories, including at least: sans — Be Vietnam Pro, Montserrat, Inter, Nunito, Lexend, Quicksand, Josefin Sans, Raleway, Work Sans, Manrope, Plus Jakarta Sans, Roboto; serif — Playfair Display, Lora, Cormorant Garamond, Cormorant, EB Garamond, Noto Serif, Prata, Merriweather, Bodoni Moda, Libre Caslon Text; script — Great Vibes, Dancing Script, Allura, Alex Brush, Imperial Script, Ephesis, Corinthia, Ms Madi, Moon Dance, Water Brush, Love Light, Updock, Fleur De Leah, Petemoss, Charm, Pinyon Script, Parisienne, Tangerine; display — Pacifico, Lobster, Pattaya, Mali, Itim, Charmonman, Srisakdi, Grandiflora One.
- [ ] **Step 2: Write `tools/fetch_fonts.py`** — for each candidate, download the family folder from `github.com/google/fonts` (`ofl/<lowercasename>/` or `apache/<name>/`) via the GitHub contents API, keep regular/italic/bold variable or static files plus the license file, verify every char of the Vietnamese sample with fontTools `cmap`, drop failures, write `manifest.json`, print counts per category, and copy the first rejected candidate's regular file (OFL) to `tests/data/non_vietnamese.ttf` for Task 5's import test. Exit non-zero if fewer than **50** families pass or any category has fewer than **8**.
- [ ] **Step 3: Run** `python3 tools/fetch_fonts.py` → prints counts, exit 0.
- [ ] **Step 4: Write failing tests** `tests/test_fonts.cpp`
  - `test_bundledAllVietnamese`: `loadBundled(NI_ASSETS_DIR "/fonts")` true; every `fonts()` entry passes `supportsVietnamese`; count ≥ 50.
  - `test_everyBundledFontHasLicense`: every manifest entry's `licenseFile` exists and license ∈ {OFL, Apache-2.0}.
  - `test_categoriesPopulated`: each of Script/Serif/Sans/Display ≥ 8.
  - `test_importRejectsNonVietnamese`: `importUserFont(tests/data/non_vietnamese.ttf)` → `nullopt`, error mentions `tiếng Việt`.
  - `test_importUserFont`: importing a copy of a bundled font file under a temp name → entry with `bundled == false`, category `User`, file copied into AppDataLocation/fonts.
  - `test_recentsOrderAndLimit`: mark 12 families → `recent().size() == 10`, first is the last marked.
  (`NI_ASSETS_DIR` is a compile definition pointing at `assets/`; QSettings uses `QStandardPaths::setTestModeEnabled(true)`.)
- [ ] **Step 5: Run** → FAIL, implement `font_library`, run → PASS.
- [ ] **Step 6: Commit** `feat: bundled Vietnamese-capable font library`

---

### Task 6: Text variables and NFC normalization

**Files:**
- Create: `src/core/text_vars.{h,cpp}`, `tests/test_text_vars.cpp`

**Interfaces:**
- Produces: `QString normalizeInput(const QString&)` (NFC + trim trailing whitespace per line), `QString resolveVars(const QString& text, const CoupleInfo&)` (replaces `{{bride}}`, `{{groom}}`, `{{date}}`, `{{venue}}`, `{{brideInitial}}`, `{{groomInitial}}`; initials = first letter of the last word of the name, uppercase, e.g. "Nguyễn Thị Lan" → "L"; empty value → the Vietnamese placeholder `Tên cô dâu`, `Tên chú rể`, `Ngày cưới`, `Địa điểm`, `A`, `B`), `QStringList usedVars(const QString& text)`.

- [ ] **Step 1: Failing tests**
  - `test_nfdNormalizedToNfc` (Review Focus 4): `normalizeInput(QString("Nguyễn"))` == `"Nguyễn"` and has length 6.
  - `test_resolve`: `resolveVars("{{bride}} & {{groom}} · {{date}}", {"Lan","Minh","12.12.2026",""})` == `"Lan & Minh · 12.12.2026"`.
  - `test_emptyUsesPlaceholder`: empty bride → `"Tên cô dâu"`.
  - `test_unknownVarUntouched`: `"{{foo}}"` stays `"{{foo}}"`.
  - `test_initials`: bride "Nguyễn Thị Lan", groom "Trần Minh" → `"{{brideInitial}} & {{groomInitial}}"` == `"L & M"`.
- [ ] **Step 2–4:** run FAIL → implement → run PASS.
- [ ] **Step 5: Commit** `feat: couple-info text variables and NFC input`

---

### Task 7: SVG decorations and paper textures

**Files:**
- Create: `tools/generate_decorations.py`, `tools/generate_textures.py`, `assets/decorations/*.svg` + `assets/decorations/index.json` (generated), `assets/textures/*.jpg` + `index.json` (generated), `tests/test_assets_decor.cpp`

**Interfaces:**
- Produces: `assets/decorations/index.json` = `[{"id": "divider-01", "group": "divider|corner|frame|floral|heart|ring|monogram|sparkle", "aspect": w/h}]`; every SVG uses `currentColor` for strokes/fills so the renderer can tint it.
- Produces: `assets/textures/index.json` = `[{"id": "paper-01", "label": "Giấy trắng mịn"}]`, textures 2048×2048 seamless JPEG.

- [ ] **Step 1: Write `generate_decorations.py`** — parametric, original designs: ≥ 12 dividers (lines with dots/diamonds/flourish curves), ≥ 8 corner ornaments, ≥ 8 frames (thin double lines, arch, oval, rounded), ≥ 10 floral/leaf sprigs (Bézier leaves along curved stems with varied counts/angles), ≥ 4 hearts, ≥ 3 rings, ≥ 6 monogram frames (circle/diamond/laurel with an empty center), ≥ 4 sparkle clusters. Total ≥ 55.
- [ ] **Step 2: Write `generate_textures.py`** — ≥ 6 paper/linen textures (white, ivory, kraft, linen, watercolor wash, marble-light) with numpy noise, tiled seamlessly.
- [ ] **Step 3: Run both scripts.**
- [ ] **Step 4: Failing test** `test_decorationsValid`: index count ≥ 55; every file loads with `QSvgRenderer::isValid()`; rendering at 200×200 with `currentColor` set to red produces some red pixels; each group has ≥ 3 items. `test_texturesValid`: ≥ 6 textures load at 2048×2048.
- [ ] **Step 5: Run** → PASS. **Commit** `feat: original SVG decorations and paper textures`

---

### Task 8: Renderer, TIFF writer and exporter

**Files:**
- Create: `src/core/renderer.{h,cpp}`, `src/core/tiff_writer.{h,cpp}`, `src/core/exporter.{h,cpp}`, `tests/test_render_export.cpp`

**Interfaces:**
- Consumes: Document (2), crop (3), ImageProvider (4), FontLibrary (5), text_vars (6), decorations index (7).
- Produces (`renderer.h`):
```cpp
struct RenderOptions { int dpi = 300; bool includeBleed = true; QColorSpace target = QColorSpace::SRgb; bool sixteenBit = false;
                       bool preview = false; /* use proxies */ bool drawLogo = true; QString assetsDir; };
QImage renderPage(const Document&, int pageIndex, ImageProvider&, const RenderOptions&);
QSize renderSizePx(const Document&, const RenderOptions&);   // round(mmToPx(canvas + 2*bleed))
void drawText(QPainter&, const TextElement&, const QRectF& boxPx, double pxPerMm, const CoupleInfo&); // shared with canvas
```
  Images: `full()` converted to `target`, drawn through `imageToFrame` with `SmoothPixmapTransform`, clipped to frame (rounded rect if `cornerRadiusMm`), border drawn inside. Background BlurredImage: proxy at 512 px, box-blurred 3 passes, scaled to fill. Text: `QTextLayout` with letter spacing, line height, alignment, outline via `QPainterPath::addText` stroke, shadow via blurred offscreen layer. Hidden elements are skipped. Element `opacity` and `rotationDeg` applied around rect center.
- Produces (`exporter.h`):
```cpp
enum class ExportFormat { Jpeg, Png, Tiff8, Tiff16, Pdf };
enum class ColorTarget { Source, SRgb, AdobeRgb, CustomIcc };
struct ExportSettings { ExportFormat format = ExportFormat::Jpeg; int jpegQuality = 95; ColorTarget color = ColorTarget::AdobeRgb; QString iccPath;
                        double scale = 1.0; bool includeBleed = true; QString outputDir; QString namePattern = "{name}_{page:02}"; QList<int> pages; };
ExportSettings defaultExportSettings(DocKind);   // Social -> JPEG q95, SRgb, no bleed; others -> JPEG q95, AdobeRgb, bleed as doc
struct ExportResult { bool ok = false; QStringList files; QString error; QStringList missingImages; };
ExportResult exportDocument(const Document&, const ExportSettings&, ImageProvider&, const FontLibrary&, std::function<bool(int done, int total)> progress); // progress returns false = cancel
QString expandName(const QString& pattern, const Document&, int pageIndex);   // tokens {name} {page} {page:02} {date} {bride} {groom}
```
  `ColorTarget::Source` = color space of the first image element on the page, else sRGB. PDF: one `QPdfWriter` per document, resolution = dpi × scale, page size = canvas + bleed, one PDF page per page, images drawn at full res. TIFF via `tiff_writer.h`: `bool writeTiff(const QImage& rgb8or16, const QByteArray& icc, int dpi, const QString& path, QString* error)` (libtiff, LZW, `TIFFTAG_ICCPROFILE`, RGB 8 or 16 bps, resolution tags). JPEG/PNG via `QImageWriter` with `colorSpace` set so ICC is embedded and DPI via `setDotsPerMeterX/Y`.

- [ ] **Step 1: Failing tests** `tests/test_render_export.cpp` (fixtures: generated solid-color and gradient images in a temp dir)
  - `test_renderSizeAlbumWithBleed`: album 300×400 spread, bleed 3, dpi 300 → `renderSizePx == QSize(7122, 4795)` (606 mm × 406 mm).
  - `test_imageFillsFrame`: frame at (10,10,100,100) mm with a pure blue image → pixel at frame center is blue, pixel 1 mm outside is background white.
  - `test_textRendersVietnamese`: text "Nguyễn Thị Ánh" in a bundled script font renders non-background pixels inside the box and none outside the box + 2 mm (no overflow beyond rotation-free box).
  - `test_hiddenElementSkipped`.
  - `test_exportJpegEmbedsProfile`: AdobeRgb export → reading the file with `QImageReader` gives `colorSpace() == QColorSpace::AdobeRgb`, size equals `renderSizePx`, `dotsPerMeterX` ≈ 11811.
  - `test_exportTiff16`: libtiff reading back shows `BITSPERSAMPLE == 16`, ICC tag present.
  - `test_exportPdfPages`: 3-page album → PDF file starts with `%PDF`, contains `/Count 3`.
  - `test_adobeRgbSourceConvertedToSrgb` (Review Focus 3): Adobe RGB tagged mid-gray-green image exported to sRGB JPEG; pixel equals `QColorSpace` transform of source value within ±3.
  - `test_exportRefusesMissingImages` (Review Focus 2): one linked file deleted → `ok == false`, `missingImages` lists it, `error` is the Vietnamese message `"Không tìm thấy ảnh gốc, hãy liên kết lại trước khi xuất:"` followed by the paths, no output files created.
  - `test_neverOverwrites` (Review Focus 5): export twice to the same folder → second run produces `..._01_1.jpg`; first file's mtime unchanged.
  - `test_socialScale2`: social 4:5 with `scale = 2` → JPEG 2160×2700.
  - `test_expandName`: `{name}_{page:02}` for `wedding.nidesign` page index 2 → `wedding_03`.
- [ ] **Step 2: Run** → FAIL.
- [ ] **Step 3: Implement** renderer, tiff_writer, exporter.
- [ ] **Step 4: Run** → PASS.
- [ ] **Step 5: Commit** `feat: page renderer and print-quality exporter`

---

### Task 9: Face detection and focus point

**Files:**
- Create: `src/core/face_detector.{h,cpp}`, `assets/models/face_detection_yunet_2023mar.onnx` (from `opencv/opencv_zoo`, MIT license; keep `assets/models/LICENSE-yunet`), `tests/test_face.cpp`, `tests/data/face_portrait.jpg` (an original photo the studio provides, or a CC0 image from Wikimedia/Unsplash-CC0 documented in `tests/data/SOURCES.md`)

**Interfaces:**
- Produces: `class FaceDetector { public: bool load(const QString& onnxPath, QString* error); QVector<QRectF> detect(const QImage& proxy) const; /* normalized rects, score ≥ 0.7 */ };`, `QPointF focusPoint(const QVector<QRectF>& faces)` — center of the union of faces shifted up by 10% of union height; no faces → `(0.5, 0.4)`. `FaceDetector& sharedFaceDetector()` loading from the assets dir once; detection runs on a ≤ 1024 px proxy.

- [ ] **Step 1: Failing tests** — `test_focusNoFaces` → (0.5, 0.4); `test_focusUnion` two rects → expected point; `test_detectsFace` on the fixture → ≥ 1 face whose center lies in the fixture's documented face box; `test_missingModelGraceful`: `load("/nope")` false, `detect` returns empty.
- [ ] **Step 2–4:** FAIL → implement → PASS.
- [ ] **Step 5: Commit** `feat: face-aware focus point`

---

### Task 10: Template schema, library, apply and save-as-template

**Files:**
- Create: `src/core/template.{h,cpp}`, `tests/test_template.cpp`, `tests/data/templates/` (3 hand-written fixture templates)

**Interfaces:**
- Consumes: Document (2), crop `autoFill` (3), ImageProvider `info` (4), text_vars (6), FaceDetector (9).
- Produces template JSON schema (normalized 0–1 coords relative to the page; for `text` kind relative to the decor's own box):
```json
{ "id": "collage-3-hero-01", "kind": "text|collage|social|album", "name": "Ghép 3 — ảnh lớn trái",
  "tags": ["3 ảnh"], "aspect": 0.8, "spread": false, "imageCount": 3,
  "background": {"kind": "color|texture|blurredImage", "color": "#FFFFFFFF", "textureId": "paper-02"},
  "slots": [{"rect": [x,y,w,h], "orientation": "portrait|landscape|any", "cornerRadius": 0.0, "border": 0.0, "borderColor": "#FFFFFFFF"}],
  "texts": [{"rect": [x,y,w,h], "rotation": 0, "text": "{{bride}} & {{groom}}",
             "style": {"family": "Great Vibes", "sizeRel": 0.06, "color": "#FF3A2E2A", "letterSpacingPct": 0, "lineHeight": 1.2,
                       "align": "center", "uppercase": false, "shadow": false, "outline": false}}],
  "decorations": [{"svg": "divider-03", "rect": [x,y,w,h], "rotation": 0, "tint": "#FFC9A96E"}] }
```
  `sizeRel` = font size as a fraction of page height (text kind: of decor box height).
- Produces (`template.h`):
```cpp
struct Template { /* fields mirroring JSON */ QString id, kind, name; QStringList tags; double aspect; bool spread; int imageCount; /* … */ bool userMade = false; };
class TemplateLibrary {
public:
  int loadDir(const QString& dir, QStringList* errors);                 // recursive, returns count
  QVector<const Template*> query(const QString& kind, std::optional<int> imageCount = {}, std::optional<double> aspect = {}) const; // aspect match ±15% first, others after
  const Template* byId(const QString&) const;
};
std::optional<Template> parseTemplate(const QJsonObject&, QString* error);
void applyTemplate(Page&, const DocSettings&, const Template&, const QStringList& imagePaths, ImageProvider&, FaceDetector*);
  // replaces page content; images assigned to slots: portrait images to portrait slots first, then landscape, then any; order otherwise preserved; extra images ignored; fewer images leave empty frames (path "")
QVector<Element> placeTextDecor(const Template& textTpl, const QRectF& targetBoxMm, double pageHeightMm); // for kind "text": elements positioned inside target box
Template templateFromPage(const Page&, const DocSettings&, const QString& name);   // userMade = true; image paths dropped; text kept
bool saveUserTemplate(const Template&, QString* error);   // AppDataLocation/templates/<id>.json
```
- [ ] **Step 1: Failing tests**
  - `test_parseFixture`, `test_rejectsOutOfRangeRect` (rect value 1.2 → error).
  - `test_applyAssignsByOrientation`: slots [portrait, landscape], images [landscape.jpg, portrait.jpg] → slot 0 gets portrait.jpg.
  - `test_applyFewerImages`: 3 slots, 1 image → 3 image elements, two with empty path.
  - `test_applyUsesFocus`: with a fake detector returning a face at top → crop center y < 0.5.
  - `test_queryAspect`: library with aspects 0.75 and 1.33 → `query("album", {}, 0.8)` lists the 0.75 template first.
  - `test_saveAsTemplateRoundTrip`: page → `templateFromPage` → `applyTemplate` onto a new page reproduces element rects (±0.1 mm) and text.
- [ ] **Step 2–4:** FAIL → implement → PASS.
- [ ] **Step 5: Commit** `feat: template engine`

---

### Task 11: Template library generation (≥ 360 templates) and contact sheet

**Files:**
- Create: `tools/generate_templates.py`, `tools/phrases.json`, `assets/templates/**.json` (generated, committed), `tests/test_template_library.cpp`; Modify: `src/app/main.cpp` (CLI flag)

**Interfaces:**
- Consumes: manifest (5), decorations index (7), schema (10).
- Produces: CLI `ni-editor --render-template-sheet <outDir>` — renders every template with placeholder images (generated neutral photos with gray gradients) into contact sheets of 6×5 thumbnails, one PNG per kind and page of 30, labelled with template id. Used by the studio for review and by the template browser thumbnail cache (Task 14 reuses the same thumbnail function `QImage renderTemplateThumb(const Template&, QSize, ImageProvider&, const FontLibrary&)` added to `template.h`).

- [ ] **Step 1: Write `tools/phrases.json`** — ≥ 40 English phrases (Our Wedding, Save the Date, Just Married, Love Story, Forever & Always, Mr & Mrs, The Beginning of Forever, Happily Ever After, Together…) and ≥ 40 Vietnamese phrases (Ngày chung đôi, Trăm năm hạnh phúc, Mãi bên nhau, Về chung một nhà, Thương nhau trọn đời, Lễ thành hôn, Tình yêu của chúng mình…) — all original wording, no song lyrics or poems.
- [ ] **Step 2: Write `generate_templates.py`** — deterministic (fixed seed). Font pairings only from manifest families; decoration ids only from the decorations index.
  - **text (≥ 120):** phrase × typographic recipe. Recipes (≥ 10): script title alone; script title + spaced uppercase serif subtitle with `{{date}}`; uppercase serif with divider above and below; monogram frame with `{{brideInitial}} & {{groomInitial}}`; stacked names with ampersand in script; date-centric layout `{{date}}` large serif numerals; Vietnamese title in serif + English script accent; vertical text column; arched-style (simulated with per-word offsets); sparkle-accent caption.
  - **collage (≥ 100):** 1–9 images × families: equal grids, hero + smaller column/row, mosaic splits (recursive guillotine cuts with ratios from {1/2, 1/3, 2/5}), film-strip, polaroid-style (white borders, slight rotations ±4°), magazine with text block; variants in gutter (0, 2%, 4%), outer margin (0, 4%, 8%), corner radius (0, 2%); aspects 1.0, 0.8, 1.25, 0.707, 1.414.
  - **social (≥ 60):** 1:1, 4:5, 9:16 × 1–4 images × text overlay styles (bottom band, centered names over photo with shadow, side panel, framed photo on texture).
  - **album (≥ 80):** single page and spread for aspects of 25×30 and 30×40 (portrait and landscape): 1–6 images per page/spread, full-bleed hero, spread-crossing panorama (slot spans the gutter), text-only intro page with couple names and date, closing page; keep critical slots and all text ≥ safe margin (5 mm relative) from edges and ≥ 10 mm from the spread center for text.
- [ ] **Step 3: Run** `python3 tools/generate_templates.py` → prints counts per kind.
- [ ] **Step 4: Failing test** `tests/test_template_library.cpp`
  - `test_minimumCounts`: text ≥ 120, collage ≥ 100, social ≥ 60, album ≥ 80.
  - `test_allParseAndUnique`: zero parse errors; ids unique.
  - `test_referencesExist`: every `family` in manifest, every `svg` in decorations index, every `textureId` in textures index.
  - `test_textInsideSafeArea`: for album/social/collage, every text rect inside [0.0, 1.0] and, for album spreads, does not cross x = 0.5 ± (10 mm / spread width at 25×30).
  - `test_collageCoverage`: for every collage slot set, slots do not overlap by more than 1% of page area unless the template is tagged `polaroid`.
  - `test_albumBothSizes`: album templates exist for aspects of 250/300, 300/250, 300/400, 400/300 and their spreads (±0.02).
- [ ] **Step 5: Run** → PASS; run `./build/src/app/ni-editor --render-template-sheet /tmp/sheets` and inspect several sheets visually (Read the PNGs); fix ugly recipes (cramped text, clashing fonts, unbalanced layouts) and regenerate.
- [ ] **Step 6: Commit** `feat: generated wedding template library (≥360 templates)`

---

### Task 12: Snapping and auto album layout

**Files:**
- Create: `src/core/snapping.{h,cpp}`, `src/core/auto_layout.{h,cpp}`, `tests/test_snap_layout.cpp`

**Interfaces:**
- Produces (`snapping.h`): `struct SnapGuide { Qt::Orientation orientation; double posMm; }; struct SnapResult { QRectF rect; QVector<SnapGuide> guides; };` `SnapResult snapMove(QRectF moving, const QVector<QRectF>& others, QRectF pageMm, double safeMarginMm, double thresholdMm)` — snaps left/center/right and top/middle/bottom of `moving` to page edges, page center, safe margins, spread center line (pass via `others` as a zero-width rect), and others' edges/centers; independent per axis; nearest within threshold wins. `SnapResult snapResize(QRectF rect, Qt::Edges activeEdges, …same…)` snaps only the moving edges.
- Produces (`auto_layout.h`): `struct PagePlan { QString templateId; QStringList images; };` `QVector<PagePlan> planAlbum(const QVector<ImageInfo>& images, const TemplateLibrary&, const DocSettings&, int maxPerSpread = 4)` — keeps image order; chunk sizes vary between 1 and `maxPerSpread` (first spread uses an intro template from tag `intro` with 1 image; a spread with a single landscape image prefers a `panorama` template); chooses the template whose slot orientation pattern best matches the chunk (count of mismatches minimized); never the same template id on consecutive spreads.

- [ ] **Step 1: Failing tests**
  - `test_snapToPageCenter`: rect center 1.5 mm from page center, threshold 2 → snapped, one vertical guide at center.
  - `test_noSnapBeyondThreshold`.
  - `test_snapToOtherEdge`.
  - `test_resizeSnapsOnlyActiveEdge`.
  - `test_planUsesAllImagesInOrder`: 23 mixed images → concatenated `images` of all plans == input order; every plan ≤ 4 images; no consecutive duplicate template ids; each plan's image count equals its template's `imageCount`.
  - `test_planOrientationMatch`: 2 portraits in a chunk → chosen template's slots both portrait or any.
- [ ] **Step 2–4:** FAIL → implement → PASS.
- [ ] **Step 5: Commit** `feat: snapping and album auto-layout`

---

### Task 13: DocumentModel and undo

**Files:**
- Create: `src/core/document_model.{h,cpp}`, `tests/test_document_model.cpp`

**Interfaces:**
- Produces:
```cpp
class DocumentModel : public QObject { Q_OBJECT
public:
  explicit DocumentModel(Document doc, QObject* parent = nullptr);
  const Document& doc() const; QUndoStack* undoStack();
  void editPage(int page, const std::function<void(Page&)>& mutate, const QString& label, int mergeKey = -1); // pushes EditPageCommand(before, after)
  void editDocument(const std::function<void(Document&)>& mutate, const QString& label);   // couple info, logo, settings, pages add/remove/reorder
  bool isDirty() const; void markSaved();
signals: void pageChanged(int page); void documentChanged();
};
```
  `EditPageCommand` stores full `Page` before/after; `mergeWith` merges commands with the same `mergeKey` and page (used for continuous drags: key = hash of element id + gesture start time). Convenience helpers in the same header: `void moveElements(DocumentModel&, int page, const QStringList& ids, QPointF deltaMm, int mergeKey)`, `setElementRect`, `setCrop`, `setText`, `setTextStyle`, `reorder(…, int delta /* +1 up, -1 down, +∞ top */)`, `setLocked`, `setHidden`, `group`, `ungroup`, `addElement`, `removeElements`, `setBackground`.
- [ ] **Step 1: Failing tests** — `test_undoRedoMove`; `test_dragMergesIntoOneUndo` (10 moves same key → 1 undo step); `test_reorderTop`; `test_groupMovesTogether` (moving one grouped id moves all group members); `test_lockedNotMoved` (`moveElements` skips locked); `test_dirtyFlag`.
- [ ] **Step 2–4:** FAIL → implement → PASS.
- [ ] **Step 5: Commit** `feat: undoable document model`

---

### Task 14: Canvas — items, selection, handles, snapping, keyboard

**Files:**
- Create: `src/ui/canvas_view.{h,cpp}`, `src/ui/canvas_items.{h,cpp}`, `tests/test_ui_canvas.cpp`

**Interfaces:**
- Consumes: DocumentModel (13), renderer `drawText` (8), crop (3), ImageProvider proxy + `displayColorSpace` (4), snapping (12).
- Produces:
```cpp
class CanvasView : public QGraphicsView { Q_OBJECT
public:
  CanvasView(DocumentModel*, ImageProvider*, const FontLibrary*, QWidget* parent = nullptr);
  void setPage(int page); int page() const;
  QStringList selectedIds() const; void selectIds(const QStringList&);
  void zoomToFit(); void setZoom(double factor);
  QPointF mmToScene(QPointF) const;  // 1 scene unit = 1 mm
  bool cropMode() const;
  QGraphicsItem* itemFor(const QString& elementId) const;
signals: void selectionChanged(const QStringList& ids); void requestCropTool(const QString& elementId);
};
```
  Item accessors used by tests: `ResolutionLevel FrameItem::resolutionLevel() const`, `QString TextItem::displayText() const` (text after `resolveVars`).
  Scene draws: page (white), bleed area (outside page, light red tint), safe-margin dashed line, spread center line; elements as `FrameItem` (draws proxy through `imageToFrame`; empty frame shows "Kéo ảnh vào đây" placeholder; missing file shows "Thiếu ảnh" placeholder; resolution badge yellow/red per `resolutionLevel`), `TextItem` (draws via `drawText` with resolved vars), `DecorationItem` (tinted SVG). Selection overlay: 8 handles + rotation handle 6 mm above the top edge. Corner handle on TextItem scales box and font size proportionally; side handle changes box width/height only. Corner on FrameItem/DecorationItem resizes freely (Shift keeps ratio). Snapping during move/resize with guides drawn in magenta; holding Alt disables. Keyboard: arrows 0.5 mm, Shift+arrows 5 mm, Delete removes, Ctrl+G group, Ctrl+Shift+G ungroup, Ctrl+] / Ctrl+[ forward/back, Ctrl+Z / Ctrl+Y undo/redo, Ctrl+D duplicate. Drag-and-drop image files from the OS onto a frame sets its path (autoFill with focus); onto empty canvas adds a new frame. Dragging a frame's image onto another frame swaps paths and resets both crops to autoFill.
- [ ] **Step 1: Failing tests** (`QTest` with `QT_QPA_PLATFORM=offscreen`, view 1200×900, page zoomed to fit)
  - `test_dragMovesText`: mouse press/move/release on a text element → model rect moved by the expected mm (±0.5) and one undo step.
  - `test_arrowNudge`: select, `Key_Right` → x += 0.5; `Shift+Key_Right` → x += 5.
  - `test_cornerScalesTextFont`: dragging bottom-right handle to double width → width ×2 and `sizePt` ×2 (±2%).
  - `test_sideHandleKeepsFont`: right handle → width changes, `sizePt` unchanged.
  - `test_rotateHandle`: drag rotation handle 90° around center → `rotationDeg` ≈ 90 (±2).
  - `test_snapGuideAndAltDisables`: moving near page center snaps; same with `Qt::AltModifier` doesn't.
  - `test_dropFileOnFrame`: simulated `QDropEvent` with a file URL on a frame → element path set, crop `userAdjusted == false`.
  - `test_swapFrames`.
  - `test_resolutionBadge`: element whose effective DPI is 150 → `FrameItem::resolutionLevel() == Bad`.
- [ ] **Step 2–4:** FAIL → implement → PASS.
- [ ] **Step 5: Commit** `feat: interactive design canvas`

---

### Task 15: In-frame crop mode and crop tool

**Files:**
- Create: `src/ui/crop_tool.{h,cpp}`, `tests/test_ui_crop.cpp`; Modify: `src/ui/canvas_items.{h,cpp}`, `src/ui/canvas_view.cpp`

**Interfaces:**
- Consumes: crop math (3), DocumentModel helpers `setCrop`, `setElementRect` (13), CanvasView (14).
- Produces:
  - In-frame crop mode: double-click a FrameItem → shows the whole proxy at 35% opacity outside the frame; drag pans (`center` changes), wheel or the floating slider (100–400%) zooms (`scale`), a floating rotate slider (−45°…45°) rotates; every change passes through `clampCrop` and sets `userAdjusted = true`; Enter/Escape or click outside exits; whole gesture = one undo step.
  - `class CropToolDialog : public QDialog { public: CropToolDialog(const ImageElement&, QSizeF frameMm, ImageProvider*, QWidget*); CropState resultCrop() const; QSizeF resultFrameMm() const; };` — shows the full proxy with a crop rectangle; ratio combo: Tự do, 1:1, 4:5, 2:3, 3:4, 16:9, 9:16, Theo khung, Tùy chỉnh (two spin boxes); rule-of-thirds grid; buttons Lật ngang, Lật dọc; straighten slider ±45°; Đặt lại. On accept, frame size changes to the crop aspect keeping the frame's area and center (unless ratio = Theo khung), and crop is `cropFromSourceRect`. In `DocKind::PhotoDecor` documents the photo is the frame element with id `"base"` (created by Task 17); cropping it resizes the page to the crop's pixel size at 300 DPI and the base frame to the full page, and other elements keep their position relative to the photo.
- [ ] **Step 1: Failing tests**
  - `test_doubleClickEntersCropMode`; `test_panInCropModeChangesCenterOnly` (frame rect unchanged, center changed, frame still covered: `visibleSourcePolygon` inside image).
  - `test_cropModeSingleUndo`.
  - `test_dialogRatio45`: choose 4:5 → `resultFrameMm()` aspect 0.8 (±0.001), area preserved (±1%).
  - `test_dialogFlipAndStraighten`: flip H and 5° → result crop `flipH` true and rotation 5.
  - `test_photoDecorCropResizesPage`: crop base photo to 1:1 → page width == height.
- [ ] **Step 2–4:** FAIL → implement → PASS.
- [ ] **Step 5: Commit** `feat: free cropping in frame and crop tool`

---

### Task 16: Panels — properties, font picker, template browser, page strip

**Files:**
- Create: `src/ui/properties_panel.{h,cpp}`, `src/ui/font_picker.{h,cpp}`, `src/ui/template_browser.{h,cpp}`, `src/ui/page_strip.{h,cpp}`, `tests/test_ui_panels.cpp`

**Interfaces:**
- Consumes: DocumentModel (13), FontLibrary (5), TemplateLibrary + `renderTemplateThumb` (10, 11), CanvasView signals (14).
- Produces:
  - `PropertiesPanel(DocumentModel*, FontLibrary*)` with `setSelection(int page, QStringList ids)`. Sections by selection: **Vị trí & kích thước** (X, Y, Rộng, Cao in mm, Xoay °, Độ mờ %, Khóa, Ẩn, layer buttons); **Chữ** (multi-line text edit applying `normalizeInput`, font via FontPicker, kiểu, cỡ pt, màu with eyedropper-free color dialog + 8 wedding swatches, giãn chữ, giãn dòng, căn trái/giữa/phải, IN HOA, bóng (color, độ nhòe, lệch), viền (color, độ dày)); **Ảnh** (Bo góc mm, Viền mm + màu, buttons "Cắt ảnh…" → CropToolDialog, "Thay ảnh…", "Vừa khung lại"); **Trang trí** (tint color); **Nền trang** when nothing selected (màu, texture list, ảnh mờ from a chosen photo). Every edit goes through DocumentModel helpers; spin-box edits merge into one undo step per field focus.
  - `FontPicker : QWidget` — search box, category tabs (Tất cả, Yêu thích, Gần đây, Viết tay, Có chân, Hiện đại, Trang trí, Của tôi), list items rendered in their own font with sample "Minh ♡ Lan — Ngày chung đôi", star toggle, "Thêm font…" import button; signal `fontChosen(QString family)`.
  - `TemplateBrowser : QWidget` — tabs Chữ decor / Ghép ảnh / Mạng xã hội / Album, filter by image count, thumbnails (cached PNGs under CacheLocation/thumbs, generated lazily in a `QThreadPool`), "Mẫu của tôi" section; signals `applyTemplate(QString id)` (double-click) and drag of a text template onto the canvas inserting it at drop position via `placeTextDecor`.
  - `PageStrip : QWidget` — album pages as thumbnails; add, duplicate, delete, drag to reorder (all through `editDocument`); signal `pageSelected(int)`.
- [ ] **Step 1: Failing tests**
  - `test_editXField`: set X spin to 42 → element x == 42; one undo step.
  - `test_textEditNormalizes`: typing NFD into the text box stores NFC.
  - `test_fontPickerFilterFavorites`.
  - `test_templateBrowserCountsByTab`: tab counts equal library counts per kind.
  - `test_pageStripReorder`: move page 3 to 1 → `doc().pages[0].id` is the old third id; undoable.
- [ ] **Step 2–4:** FAIL → implement → PASS.
- [ ] **Step 5: Commit** `feat: properties, fonts, templates and pages panels`

---

### Task 17: Main window, dialogs, export flow

**Files:**
- Create: `src/ui/dialogs.{h,cpp}`, `src/ui/main_window.{h,cpp}`, `tests/test_ui_main.cpp`; Modify: `src/app/main.cpp`

**Interfaces:**
- Consumes: everything above.
- Produces:
  - `NewDocumentDialog` — cards for **Decor chữ lên ảnh** (choose photo → page = photo size at 300 DPI, one full-page frame + suggested text decor), **Ghép ảnh / BTS**, **Mạng xã hội** (1:1, 4:5, 9:16), **Album** (25×30 / 30×40, dọc/ngang, trang đơn/trang đôi, số trang), **Khổ tùy chỉnh** (cm, DPI, lề xén); returns `Document`.
  - `CoupleInfoDialog` — Tên cô dâu, Tên chú rể, Ngày cưới, Địa điểm; writes `Document.couple` through `editDocument`.
  - `ExportDialog` — format, chất lượng JPEG, hệ màu (Theo ảnh gốc / sRGB / Adobe RGB / Chọn file ICC…), kích thước ×1/×2 (social only), có lề xén, trang (tất cả / trang hiện tại / khoảng), thư mục, mẫu tên file with live preview of the first name; defaults from `defaultExportSettings(kind)`; runs `exportDocument` in a worker thread with a progress bar and Hủy; on missing images shows the error and a "Liên kết lại…" button.
  - `MainWindow` — layout: left `TemplateBrowser`, center `CanvasView` (+ `PageStrip` below for albums), right `PropertiesPanel`; menus Tệp (Mới, Mở, Mở gần đây, Lưu, Lưu thành…, Xuất…, Lưu trang thành mẫu…), Sửa (Hoàn tác, Làm lại, Nhân bản, Xóa), Thiết kế (Thông tin cặp đôi…, Tự dàn album…, Logo studio…), Xem (Vừa màn hình, 100%, Hiện lề xén, Hiện vùng an toàn), Cài đặt (Profile màu màn hình…). "Tự dàn album…" picks images and applies `planAlbum`, creating/replacing pages. On open, if `missingImages` non-empty → relink dialog listing files with "Tìm…" per file (uses `relinkImage`). Unsaved-changes prompt on close. Autosave every 2 minutes to `AppDataLocation/autosave/` and offer recovery on next start.
- [ ] **Step 1: Failing tests**
  - `test_newAlbumDialogCreatesSpreads`: 30×40 dọc, trang đôi, 10 trang → document with 10 pages, `spread == true`, page size 300×400, bleed 3.
  - `test_coupleInfoUpdatesTexts`: set bride → canvas TextItem shows the name (query rendered text via `TextItem::displayText()`).
  - `test_exportDialogDefaultsSocial`: social doc → format JPEG, color sRGB, bleed off.
  - `test_openWithMissingImagesShowsRelink`: open fixture with a missing file → relink dialog visible (found via `findChild`).
  - `test_autoLayoutMenuFillsAlbum`: 12 images → pages created, all images placed once.
- [ ] **Step 2–4:** FAIL → implement → PASS.
- [ ] **Step 5: Manual check:** run the app (offscreen screenshot via `QWidget::grab()` from a `--screenshot <file>` debug flag) and Read the PNG to verify layout and Vietnamese text render properly.
- [ ] **Step 6: Commit** `feat: main window, new document, couple info and export`

---

### Task 18: Windows and macOS packages

**Files:**
- Create: `.github/workflows/build.yml`, `packaging/windows/ni-editor.iss`, `packaging/macos/make_dmg.sh`, `packaging/README.md` (Vietnamese install guide); Modify: `CMakeLists.txt` (install rules, version `0.1.0`, Windows icon/resource, macOS bundle info `com.namitaly.nieditor`)

**Interfaces:**
- Produces: CI artifacts `NI-Editor-Setup-0.1.0.exe` (Inno Setup, per-machine install, Start-menu + desktop shortcut, `.nidesign` file association) and `NI-Editor-0.1.0-arm64.dmg`.
- Precondition: a GitHub repository for the project (ask the user for one, or the user creates it); without it, produce the Linux build and the packaging scripts and report that Windows/macOS installers need the repo.

- [ ] **Step 1: Write the workflow** — matrix `windows-2022` (Qt 6.5.3 msvc2019_64 via `jurplel/install-qt-action`, OpenCV + libtiff via `vcpkg` manifest `vcpkg.json`, `windeployqt`, Inno Setup `iscc`) and `macos-14` (Qt 6.5.3 via the same action, `brew install opencv libtiff`, `macdeployqt -dmg` wrapped by `make_dmg.sh`); both run `ctest` with `QT_QPA_PLATFORM=offscreen` before packaging; upload artifacts.
- [ ] **Step 2: Verify locally** what can be: `cmake --install build --prefix /tmp/ni-install` places binary, `assets/` (fonts, templates, decorations, textures, models) next to it; app started from the install prefix finds assets (`NI_ASSETS_DIR` falls back to `<appDir>/assets` at runtime).
- [ ] **Step 3: Push and confirm** both CI jobs green and artifacts download; install the Windows build on one studio machine (user) — open, create a 30×40 album, export PDF and JPEG.
- [ ] **Step 4: Commit** `build: Windows installer and macOS dmg`

---

## Spec coverage map

| Spec section | Tasks |
|---|---|
| 7.1 product types & sizes | 1, 17 |
| 7.2 template library & save-as-template | 10, 11, 16, 17 |
| 7.3 frames, face fill, free crop, auto album, resolution warning | 3, 9, 12, 14, 15, 17 |
| 7.4 text, couple info, logo | 6, 8, 13, 14, 16, 17 |
| 7.5 fonts | 5, 16 |
| 7.6 non-destructive, formats, color, batch, naming, relink | 2, 4, 8, 17 |
| 3 anti-goals (quality, color, diacritics, speed, originality, originals untouched) | 4, 5, 7, 8, 11, Review Focus |
| 4 constraints (Windows/Mac, GTX 1650) | 4 (proxies), 18 |
| 10 tech direction, installer | 1, 18 |
| 11 acceptance (color match with Photoshop, print resolution, Vietnamese fonts) | 4, 5, 8 |
