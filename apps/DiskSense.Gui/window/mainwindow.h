#ifndef WINDOW_MAINWINDOW_H
#define WINDOW_MAINWINDOW_H

#include <QMainWindow>

#include "window/registry.h"
#include "window/window_frame.h"

class QMenu;
class QTabWidget;

// The frame of the program: the menus, the tabs and the line that says how the scans go. What each tab and each
// dialog does is in its own folder.
class MainWindow : public QMainWindow, public WindowFrame {
    Q_OBJECT

public:
    explicit MainWindow(Services& services, QWidget* parent = nullptr);

    void showTab(const QString& name) override;
    void openDialog(const QString& name) override;
    void scan(const QString& folder) override;
    void showMessage(const QString& text) override;

protected:
    bool event(QEvent* event) override;

private:
    void addMenus();
    void addDialogs(QMenu* menu, DialogEntry::Menu which);
    void addTabs();
    void showScans();

    Services& m_services;
    QTabWidget* m_tabs;
};

#endif // WINDOW_MAINWINDOW_H
