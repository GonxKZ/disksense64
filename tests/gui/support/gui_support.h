#ifndef TESTS_GUI_SUPPORT_GUI_SUPPORT_H
#define TESTS_GUI_SUPPORT_GUI_SUPPORT_H

#include <filesystem>

#include <QAction>
#include <QPushButton>

#include "window/mainwindow.h"

namespace test_support {

// The menu entry or the button with exactly this text. The test stops if there is none.
QAction* menuEntry(MainWindow& window, const QString& text);
QPushButton* button(MainWindow& window, const QString& text);

// What a person reads with the mouse over the menu entry. Empty if its menu does not show it.
std::string hint(const QAction& entry);

// Everything that the panels of results of all the tabs say
std::string results(MainWindow& window);

// Types this path in the next file dialog that opens, and accepts it.
void answerFileDialog(const std::filesystem::path& path);

// Starts the scan as the welcome dialog does, and waits for it.
void scanFolder(MainWindow& window, const std::filesystem::path& folder);
void waitForScan(MainWindow& window);

} // namespace test_support

#endif // TESTS_GUI_SUPPORT_GUI_SUPPORT_H
