#pragma once
#include <QWidget>
#include "font_library.h"

class QLineEdit;
class QListWidget;
class QTabBar;

namespace ni {

class FontPicker : public QWidget {
    Q_OBJECT
public:
    enum Tab { All, Favorites, Recent, Script, Serif, Sans, Display, Cjk, User };
    explicit FontPicker(FontLibrary*, QWidget* parent = nullptr);
    void setFilterTab(Tab);
    void setSearch(const QString&);
    QStringList visibleFamilies() const;
    void setCurrentFamily(const QString&);

signals:
    void fontChosen(const QString& family);

private:
    void refresh();
    FontLibrary* m_lib;
    QLineEdit* m_search;
    QTabBar* m_tabs;
    QListWidget* m_list;
};

}  // namespace ni
