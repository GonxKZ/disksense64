#include <doctest/doctest.h>

#include <QApplication>
#include <QMessageBox>

#include "tests/gui/support/gui_support.h"

TEST_CASE("it says the version of the program and its license") {
    QApplication::setApplicationVersion("7.8.9");
    const test_support::Scene scene;

    test_support::menuEntry(scene.window, "About")->trigger();

    const auto* about = scene.window.findChild<QMessageBox*>();
    REQUIRE(about);
    CHECK(about->isVisible());
    CHECK(about->text().toStdString() == doctest::Contains("DiskSense64 7.8.9"));
    CHECK(about->text().toStdString() == doctest::Contains("MIT license"));
}
