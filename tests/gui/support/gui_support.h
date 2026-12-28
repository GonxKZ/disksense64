#ifndef TESTS_GUI_SUPPORT_GUI_SUPPORT_H
#define TESTS_GUI_SUPPORT_GUI_SUPPORT_H

#include <filesystem>

class MainWindow;

namespace test_support {

// Scans the folder as the welcome dialog does, and waits until it ends.
void scanFolder(MainWindow& window, const std::filesystem::path& folder);

// Types this path in the next file dialog that opens, and accepts it.
void answerFileDialog(const std::filesystem::path& path);

} // namespace test_support

#endif // TESTS_GUI_SUPPORT_GUI_SUPPORT_H
