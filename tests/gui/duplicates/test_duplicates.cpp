#include <doctest/doctest.h>

#include "tests/gui/support/gui_support.h"
#include "tests/support/test_support.h"

TEST_CASE("with two equal files, the search says that it is not finished and Apply Action is off") {
    test_support::setVariable("DISKSENSE_ALLOW_DELETE", "1");
    test_support::TemporaryFolder folder;
    test_support::writeFile(folder.path() / "one.bin", std::string(5000, 'a'));
    test_support::writeFile(folder.path() / "two.bin", std::string(5000, 'a'));
    const auto before = test_support::readTree(folder.path());
    MainWindow window;
    test_support::scanFolder(window, folder.path());

    test_support::button(window, "Find Duplicates")->click();

    CHECK(test_support::results(window) == doctest::Contains("docs/guia/duplicados.md"));

    QPushButton* apply = test_support::button(window, "Apply Action");
    REQUIRE_FALSE(apply->isEnabled());
    CHECK(apply->toolTip().toStdString() == doctest::Contains("docs/guia/duplicados.md"));
    apply->click();
    CHECK(test_support::readTree(folder.path()) == before);
}
