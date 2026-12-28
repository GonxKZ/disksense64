#include <doctest/doctest.h>

#include "platform/util/trash.h"
#include "tests/gui/support/gui_support.h"
#include "tests/support/test_support.h"

TEST_CASE("restoring is off and does not replace the file that is now in that place") {
    test_support::setVariable("DISKSENSE_ALLOW_DELETE", "1");
    test_support::TemporaryFolder folder;
    const auto file = folder.path() / "notes.txt";
    test_support::writeFile(file, "old");
    REQUIRE(platform::move_to_trash(file.string()));
    test_support::writeFile(file, "new");
    MainWindow window;

    QAction* restore = test_support::menuEntry(window, "Restore from Trash...");
    REQUIRE_FALSE(restore->isEnabled());
    CHECK(test_support::hint(*restore) == doctest::Contains("docs/guia/limpieza.md"));
    restore->trigger();

    CHECK(test_support::readFile(file) == "new");
    CHECK(platform::list_trash().size() == 1);
}
