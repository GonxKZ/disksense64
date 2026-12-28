#include <doctest/doctest.h>

#include <QTest>

#include "tests/gui/support/gui_support.h"
#include "tests/support/test_support.h"

TEST_CASE("Analyze lists what is left over, and the two buttons that move files are off") {
    test_support::setVariable("DISKSENSE_ALLOW_DELETE", "1");
    test_support::TemporaryFolder folder;
    test_support::writeFile(folder.path() / "old.log", "mine");
    const auto before = test_support::readTree(folder.path());
    MainWindow window;

    test_support::answerFileDialog(folder.path());
    test_support::button(window, "Analyze")->click();
    REQUIRE(QTest::qWaitFor([&] { return test_support::results(window).find("old.log") != std::string::npos; }));

    for (const char* name : {"Apply Cleanup", "Undo Cleanup..."}) {
        CAPTURE(name);
        QPushButton* button = test_support::button(window, name);
        REQUIRE_FALSE(button->isEnabled());
        CHECK(button->toolTip().toStdString() == doctest::Contains("docs/guia/limpieza.md"));
        button->click();
    }
    CHECK(test_support::readTree(folder.path()) == before);
}

TEST_CASE("Analyze shows the name of a file as it is") {
    test_support::TemporaryFolder folder;
    const auto file = folder.path() / "<b>a%3.tmp";
    test_support::writeFile(file, "mine");
    MainWindow window;

    test_support::answerFileDialog(folder.path());
    test_support::button(window, "Analyze")->click();
    REQUIRE(QTest::qWaitFor([&] { return test_support::results(window).find("[FILE]") != std::string::npos; }));

    CHECK(test_support::results(window) == doctest::Contains("[FILE] " + file.string() + " (4)"));
}
