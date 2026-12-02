#pragma once
#include <QDialog>
#include <functional>

class QAction;
class QLineEdit;
class QListWidget;

namespace ni {

// Ctrl+K: type to find any command or template (accents optional), Enter to run.
class CommandPalette : public QDialog {
    Q_OBJECT
public:
    explicit CommandPalette(QWidget* parent = nullptr);
    void addCommand(const QString& title, const QString& subtitle, const QString& icon, std::function<void()> run, const QString& shortcut = {});
    void addAction(QAction*, const QString& group);  // uses the action's text, icon and shortcut
    int visibleCount() const;
    void runCurrent();

protected:
    bool eventFilter(QObject*, QEvent*) override;

private:
    void filter(const QString&);
    QLineEdit* m_search;
    QListWidget* m_list;
    std::vector<std::function<void()>> m_runs;
};

// Help → Phím tắt: every keyboard shortcut on one sheet.
class ShortcutsDialog : public QDialog {
    Q_OBJECT
public:
    explicit ShortcutsDialog(QWidget* parent = nullptr);
};

}  // namespace ni
