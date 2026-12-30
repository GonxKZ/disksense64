#ifndef TESTS_GUI_SUPPORT_GUI_SUPPORT_H
#define TESTS_GUI_SUPPORT_GUI_SUPPORT_H

#include <filesystem>
#include <functional>

#include <QAction>
#include <QPushButton>

#include "window/mainwindow.h"

namespace test_support {

// The menu entry or the button with exactly this text. The test stops if there is none.
QAction* menuEntry(MainWindow& window, const QString& text);
QPushButton* button(const QWidget& parent, const QString& text);

// What a person reads with the mouse over the menu entry. Empty if its menu does not show it.
std::string hint(const QAction& entry);

// Everything that the panels of results of all the tabs say
std::string results(MainWindow& window);

// What the line of progress says
std::string progress(const QWidget& parent);

// Types this path in the next file dialog that opens, and accepts it.
void answerFileDialog(const std::filesystem::path& path);

// Waits until it is true, and the test stops if it takes too long. These computers may be busy, so it waits a lot.
void waitUntil(const std::function<bool()>& condition);

// Starts the scan as the welcome dialog does, and waits for it.
void scanFolder(MainWindow& window, const std::filesystem::path& folder);
void waitForScan(MainWindow& window);

} // namespace test_support

#endif // TESTS_GUI_SUPPORT_GUI_SUPPORT_H
