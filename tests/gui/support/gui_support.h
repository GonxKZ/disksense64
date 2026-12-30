#ifndef TESTS_GUI_SUPPORT_GUI_SUPPORT_H
#define TESTS_GUI_SUPPORT_GUI_SUPPORT_H

#include <filesystem>
#include <functional>

#include <QAction>
#include <QCheckBox>
#include <QDialog>
#include <QPushButton>

#include "services/services.h"
#include "tests/support/test_support.h"
#include "window/mainwindow.h"

namespace test_support {

QString toQString(const std::filesystem::path& path);

// The program with its window, over a data folder and settings that nobody else uses. When it goes out of scope, it
// ends as when a person closes the window.
struct Scene {
    TemporaryFolder folder;
    // Where to put the files to scan. The rest of the folder is for the program
    std::filesystem::path files = folder.path() / "files";
    Services services{folder.path() / "data", toQString(folder.path() / "settings.conf")};
    MainWindow window{services};

    QWidget& tab(const char* name) const;
};

// page_check.h puts them around each text that goes through tr()
constexpr QChar openingMark = u'\u27E6';
constexpr QChar closingMark = u'\u27E7';

// The text of a control without these marks, and without the one of the letter that opens it with the keyboard
QString plain(QString text);

// The menu entry, the button or the box with exactly this plain text. The test stops if there is none.
QAction* menuEntry(const QWidget& parent, const QString& text);
QPushButton* button(const QWidget& parent, const QString& text);
QCheckBox* checkBox(const QWidget& parent, const QString& text);

// The field whose label has exactly this plain text. The test stops if there is none.
QWidget& withLabel(const QWidget& parent, const QString& text);
template <typename Field> Field& field(const QWidget& parent, const QString& label) {
    return dynamic_cast<Field&>(withLabel(parent, label));
}

// The dialog with this title that is open. The test stops if there is none.
QDialog* openDialog(const MainWindow& window, const QString& title);

// What a person reads with the mouse over the menu entry. Empty if its menu does not show it.
std::string hint(const QAction& entry);

// What the panel of results of the tab or the dialog says, and the line of progress over it
std::string results(const QWidget& parent);
std::string progress(const QWidget& parent);

// Writes the folder where the tab or the dialog asks for one
void writeFolder(const QWidget& parent, const std::filesystem::path& folder);

// Writes this path in the next file dialog that opens, and accepts it. If it asks whether to replace the file that is
// there, the answer is yes.
void answerFileDialog(const std::filesystem::path& path);

// Waits until it is true, and the test stops if it takes too long. These computers may be busy, so it waits a lot.
void waitUntil(const std::function<bool()>& condition);
void waitForProgress(const QWidget& parent, const std::string& text);

// Scans the folder as the menu does, and waits until the scan ends.
void scanFolder(Scene& scene, const std::filesystem::path& folder);

// Checks that, when this button of the tab reads a folder that cannot be opened, the tab says why. Without that, it
// would look like an empty one.
void checkUnreadableFolders(const char* tab, const QString& starter);

// Creates a folder that takes seconds to scan or to read, although it takes up very little.
void createSlowFolder(const std::filesystem::path& folder);

// From now on, running this program executes the lines of the script instead.
void replaceProgram(const std::string& name, const std::string& script);

} // namespace test_support

#endif // TESTS_GUI_SUPPORT_GUI_SUPPORT_H
