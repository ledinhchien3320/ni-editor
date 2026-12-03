#pragma once
#include <QMainWindow>
#include "album_planner.h"
#include "photo_tray.h"
#include <memory>
#include "document_model.h"
#include "font_library.h"
#include "image_source.h"
#include "template.h"

class QButtonGroup;
class QMenu;
class QShortcut;
class QLabel;
class QLockFile;
class QStackedWidget;
class QTimer;

namespace ni {

class CanvasView;
class ExportQueue;
class FloatingTextBar;
class CommandPalette;
class LayersPanel;
class LayoutSuggestionBar;
class PageStrip;
class PhotoTrayWidget;
class WelcomeScreen;
class PropertiesPanel;
class TemplateBrowser;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(FontLibrary*, QWidget* parent = nullptr);
    ~MainWindow() override;

    void setDocument(const Document&);
    const Document& document() const { return m_model->doc(); }
    DocumentModel* model() const { return m_model.get(); }
    ImageProvider* imageProvider() const { return m_prov.get(); }
    CanvasView* canvas() const { return m_canvas; }
    int currentPage() const;

    bool newDocument();  // shows the new-document dialog
    bool openFile(const QString& path);
    bool saveTo(const QString& path);
    bool save();
    bool saveAs();
    void exportFile();
    void exportManyDesigns();
    void setCoupleInfo(const CoupleInfo&);
    void autoLayoutAlbum(const QStringList& imagePaths);
    void applyTemplateToPage(const QString& templateId);
    void insertTextDecor(const QString& templateId, std::optional<QPointF> posMm = {});
    void insertDecoration(const QString& svgId);
    void previewTemplate(const QString& templateId);  // live look on the canvas while hovering the library
    void clearTemplatePreview();
    bool checkAutosaveRecovery();  // true if a crashed session was restored

    // Photo tray workflow (decorate photos one after another; results in "Namitaly Decor" next to the originals).
    void openPhotos(const QStringList& photos);  // adds to the tray and opens the first one
    void openTrayPhoto(const QString& photo);
    void saveAndNext();
    void syncTo(const QStringList& photos);
    PhotoTrayWidget* trayWidget() const { return m_tray; }
    ExportQueue* exportQueue() const { return m_exports.get(); }
    WelcomeScreen* welcomeScreen() const { return m_welcome; }
    bool isWelcomeVisible() const;
    void showWelcome();
    bool newDocument(const QString& preset);  // welcome-screen cards: collage | social | album-25x30 | album-30x40 | custom
    const TemplateLibrary& templateLibrary() const { return m_lib; }
    void autosaveNow() { autosave(); }
    void showLayers() { showLeftPanel(4); }
    void applyAlbumPlan(const AlbumPlan&, bool append);  // one undo step
    void openAutoAlbum(const QStringList& photos);       // the "Dàn album" dialog
    CommandPalette* buildCommandPalette();  // caller owns; menus, quick export, panels and every template
    void openCommandPalette();
    void setFocusMode(bool on);  // F: canvas only, full screen; Esc leaves
    bool isFocusMode() const { return m_focusMode; }
    void quickExport(QuickPreset);
    QString autosavePath() const;

protected:
    void closeEvent(QCloseEvent*) override;

private:
    void buildUi();
    void buildMenus();
    void attachModel();
    void updateTitle();
    void setPage(int page);
    bool maybeSave();
    void autosave();
    void showRelinkIfNeeded();
    void openCropTool(const QString& id);
    void replaceImage(const QString& id);
    void chooseBlurredBackground();
    void savePageAsTemplate();
    bool saveTrayDesign();
    void showEditor();
    void showLeftPanel(int railIndex);
    QWidget* buildTopBar();
    QWidget* buildRail();

    FontLibrary* m_fonts;
    TemplateLibrary m_lib;
    std::unique_ptr<ImageProvider> m_prov;
    std::unique_ptr<DocumentModel> m_model;
    CanvasView* m_canvas = nullptr;
    PropertiesPanel* m_props = nullptr;
    TemplateBrowser* m_browser = nullptr;
    PageStrip* m_strip = nullptr;
    QWidget* m_stripDock = nullptr;
    QLabel* m_zoomLabel = nullptr;
    QTimer* m_autosave = nullptr;
    QStackedWidget* m_stack = nullptr;
    WelcomeScreen* m_welcome = nullptr;
    QWidget* m_editor = nullptr;
    QWidget* m_topBar = nullptr;
    QWidget* m_railWidget = nullptr;
    QMenu* m_gridMenu = nullptr;
    QShortcut* m_exitFocus = nullptr;
    bool m_focusMode = false;
    bool m_wasMaximized = false;
    void buildGridMenu();
    QStackedWidget* m_leftStack = nullptr;
    QStackedWidget* m_bottom = nullptr;
    QButtonGroup* m_rail = nullptr;
    PhotoTrayWidget* m_tray = nullptr;
    FloatingTextBar* m_floatBar = nullptr;
    LayersPanel* m_layers = nullptr;
    class PhotoPoolPanel* m_pool = nullptr;
    LayoutSuggestionBar* m_suggest = nullptr;
    QLabel* m_docTitle = nullptr;
    QLabel* m_saveState = nullptr;
    std::unique_ptr<ExportQueue> m_exports;
    QString m_trayPhoto;  // photo being decorated from the tray (empty for ordinary designs)
    QString m_sessionId;
    std::unique_ptr<QLockFile> m_sessionLock;
};

}  // namespace ni
