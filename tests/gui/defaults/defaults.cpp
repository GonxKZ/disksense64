// What "Restore Defaults" leaves as it was. Only for a review
#include <doctest/doctest.h>

#include <iostream>

#include <QDialogButtonBox>
#include <QPushButton>

#include "tests/gui/support/gui_support.h"

TEST_CASE("Restore Defaults") {
    test_support::Scene scene;
    Preferences& preferences = scene.services.preferences;
    std::cout << "at the beginning: " << preferences.language().toStdString() << ", "
              << preferences.startFolder().toStdString() << std::endl;
    preferences.setScanFilters({{"/data/cache"}, {".jpg"}, 1024, 4096});
    preferences.setLanguage("es");
    preferences.setStartFolder("/data/photos");

    test_support::menuEntry(scene.window, "Settings...")->trigger();
    auto* buttons = test_support::openDialog(scene.window, "Settings")->findChild<QDialogButtonBox*>();
    buttons->button(QDialogButtonBox::RestoreDefaults)->click();
    buttons->button(QDialogButtonBox::Ok)->click();

    std::cout << "after Restore Defaults and OK: " << preferences.language().toStdString() << ", "
              << preferences.startFolder().toStdString() << ", " << preferences.scanFilters().fileTypes.size()
              << " types, " << preferences.scanFilters().excludedFolders.size() << " excluded" << std::endl;
}
