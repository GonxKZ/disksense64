#include <doctest/doctest.h>

#include "tests/gui/support/gui_support.h"

TEST_CASE("secure delete is off, even with permission to delete") {
    test_support::setVariable("DISKSENSE_ALLOW_DELETE", "1");
    test_support::Scene scene;
    const auto file = scene.files / "letter.txt";
    test_support::writeFile(file, "mine");

    QAction* secureDelete = test_support::menuEntry(scene.window, "Secure Delete File...");
    REQUIRE_FALSE(secureDelete->isEnabled());
    CHECK(test_support::hint(*secureDelete) == doctest::Contains("docs/guia/limpieza.md"));
    secureDelete->trigger();
    scene.window.openDialog("secure_delete");

    CHECK(scene.window.findChildren<QDialog*>().isEmpty());
    CHECK(test_support::readFile(file) == "mine");
}
