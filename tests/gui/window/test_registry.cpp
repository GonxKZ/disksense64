// Each tab and each dialog is a folder that adds itself: see sample_tab, sample_dialog and sample_off_dialog
#include <doctest/doctest.h>

#include <QMenu>
#include <QMenuBar>
#include <QTabWidget>

#include "tests/gui/support/gui_support.h"

using test_support::Scene;

static QStringList entriesOf(const Scene& scene, const QString& menu) {
    QStringList texts;
    for (const QAction* action : scene.window.menuBar()->actions()) {
        if (action->text().remove('&') != menu)
            continue;
        for (const QAction* entry : action->menu()->actions())
            texts << entry->text().remove('&');
    }
    return texts;
}

TEST_CASE("a tab with a folder of its own appears where it says") {
    const Scene scene;
    const auto* tabs = scene.window.findChild<QTabWidget*>();

    QStringList titles;
    for (int i = 0; i < tabs->count(); ++i)
        titles << tabs->tabText(i);

    CHECK(titles == QStringList{"Dashboard", "Deduplication", "Sample tab", "Visualization", "Residue Detection",
                                "Similarity Detection", "Disk Health", "Security Scan", "Top N Files", "Automation",
                                "Remote Scan", "Trends"});
}

TEST_CASE("a dialog with a folder of its own appears in the menu that it says, and opens") {
    const Scene scene;
    CHECK(entriesOf(scene, "Help") == QStringList{"Guided Tour...", "Sample dialog", "About"});
    const QAction* entry = test_support::menuEntry(scene.window, "Sample dialog");
    CHECK(entry->isEnabled());
    CHECK(entry->shortcut() == QKeySequence("Ctrl+F1"));

    test_support::menuEntry(scene.window, "Sample dialog")->trigger();

    CHECK(test_support::openDialog(scene.window, "Sample dialog"));
}

TEST_CASE("a dialog that says that it is off appears off, with its reason") {
    Scene scene;
    CHECK(entriesOf(scene, "Tools") ==
          QStringList{"Secure Delete File...", "Sample dialog that is off", "Restore from Trash..."});
    const QAction* entry = test_support::menuEntry(scene.window, "Sample dialog that is off");

    CHECK_FALSE(entry->isEnabled());
    CHECK(test_support::hint(*entry) == "Nobody has written it");
    // It has nothing to create
    scene.window.openDialog("sample_off_dialog");
    CHECK(scene.window.findChildren<QDialog*>().isEmpty());
}
