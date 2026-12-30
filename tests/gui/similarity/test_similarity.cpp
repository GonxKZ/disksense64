#include <doctest/doctest.h>

#include <QLabel>

#include "tests/gui/support/page_check.h"

TEST_CASE("the tab says that this function is not there yet, and has nothing to press") {
    const test_support::Scene scene;

    const auto* text = qobject_cast<const QLabel*>(&scene.tab("similarity"));

    REQUIRE(text);
    CHECK(text->text().toStdString() == doctest::Contains("yet. See docs/guia/imagenes-parecidas.md"));
    const auto report = test_support::checkTab("similarity");
    CHECK(report.problems == "");
    CHECK(report.controls == 0);
}
