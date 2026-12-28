#include <doctest/doctest.h>

#include "tests/gui/support/gui_support.h"
#include "tests/support/test_support.h"

TEST_CASE("secure delete is off, even with permission to delete") {
    test_support::setVariable("DISKSENSE_ALLOW_DELETE", "1");
    test_support::TemporaryFolder folder;
    const auto file = folder.path() / "letter.txt";
    test_support::writeFile(file, "mine");
    MainWindow window;

    QAction* secureDelete = test_support::menuEntry(window, "Secure Delete File...");
    REQUIRE_FALSE(secureDelete->isEnabled());
    CHECK(test_support::hint(*secureDelete) == doctest::Contains("docs/guia/limpieza.md"));
    secureDelete->trigger();

    CHECK(test_support::readFile(file) == "mine");
}
