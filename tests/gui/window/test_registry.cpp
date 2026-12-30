// Each tab and each dialog is a folder that adds itself: see sample_tab, sample_dialog and sample_off_dialog
#include <doctest/doctest.h>

#include <algorithm>
#include <map>

#include <QMenu>
#include <QMenuBar>
#include <QTabWidget>

#include "tests/gui/support/gui_support.h"

using test_support::Scene;

// The names of the dialogs that the menu has, from top to bottom
static QStringList dialogsOf(const Scene& scene, const QString& menu) {
    QStringList names;
    for (const QAction* entry : test_support::menuEntry(scene.window, menu)->menu()->actions())
        names << entry->objectName();
    return names;
}

// Whether they are in the order of the positions that their folders ask for, whichever they are
template <typename Entry> static bool areInOrder(const QStringList& names) {
    std::map<QString, int> positions;
    for (const Entry& entry : Registered<Entry>::all())
        positions[entry.name] = entry.position;
    return std::is_sorted(names.begin(), names.end(), [&positions](const QString& a, const QString& b) {
        return positions.at(a) < positions.at(b);
    });
}

TEST_CASE("a tab with a folder of its own appears where it says") {
    const Scene scene;
    const auto* tabs = scene.window.findChild<QTabWidget*>();

    QStringList names;
    for (int i = 0; i < tabs->count(); ++i)
        names << tabs->widget(i)->objectName();

    CHECK(areInOrder<TabEntry>(names));
    REQUIRE(names.contains("sample_tab"));
    CHECK(tabs->tabText(static_cast<int>(names.indexOf("sample_tab"))) == "Sample tab");
}

TEST_CASE("a dialog with a folder of its own appears in the menu that it says, and opens") {
    const Scene scene;
    CHECK(dialogsOf(scene, "Help").contains("sample_dialog"));
    CHECK(areInOrder<DialogEntry>(dialogsOf(scene, "Help")));
    const QAction* entry = test_support::menuEntry(scene.window, "Sample dialog");
    CHECK(entry->isEnabled());
    CHECK(entry->shortcut() == QKeySequence("Ctrl+F1"));

    test_support::menuEntry(scene.window, "Sample dialog")->trigger();

    CHECK(test_support::openDialog(scene.window, "Sample dialog"));
}

TEST_CASE("a dialog that says that it is off appears off, with its reason") {
    Scene scene;
    CHECK(dialogsOf(scene, "Tools").contains("sample_off_dialog"));
    CHECK(areInOrder<DialogEntry>(dialogsOf(scene, "Tools")));
    const QAction* entry = test_support::menuEntry(scene.window, "Sample dialog that is off");

    CHECK_FALSE(entry->isEnabled());
    CHECK(test_support::hint(*entry) == "Nobody has written it");
    // It has nothing to create
    scene.window.openDialog("sample_off_dialog");
    CHECK(scene.window.findChildren<QDialog*>().isEmpty());
}
