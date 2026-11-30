#pragma once
#include <QMainWindow>
#include <memory>
#include "document_model.h"
#include "font_library.h"
#include "image_source.h"
#include "template.h"

class QLabel;
class QLockFile;
class QTimer;

namespace ni {

class CanvasView;
class PageStrip;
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
    CanvasView* canvas() const { return m_canvas; }
    int currentPage() const;

    bool newDocument();  // shows the new-document dialog
    bool openFile(const QString& path);
    bool saveTo(const QString& path);
    bool save();
    bool saveAs();
    void exportFile();
    void setCoupleInfo(const CoupleInfo&);
    void autoLayoutAlbum(const QStringList& imagePaths);
    void applyTemplateToPage(const QString& templateId);
    void insertTextDecor(const QString& templateId, std::optional<QPointF> posMm = {});
    bool checkAutosaveRecovery();  // true if a crashed session was restored
    void autosaveNow() { autosave(); }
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
    QString m_sessionId;
    std::unique_ptr<QLockFile> m_sessionLock;
};

}  // namespace ni
