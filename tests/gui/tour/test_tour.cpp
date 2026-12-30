#include <doctest/doctest.h>

#include <QLabel>
#include <QWizard>

#include "tests/gui/support/page_check.h"

TEST_CASE("the tour opens with the menu and every page of it says something") {
    const test_support::Scene scene;
    test_support::menuEntry(scene.window, "Guided Tour...")->trigger();
    auto* tour = qobject_cast<QWizard*>(test_support::openDialog(scene.window, "Guided Tour"));
    REQUIRE(tour);

    int pages = 0;
    for (; tour->currentPage(); tour->next()) {
        ++pages;
        CHECK_FALSE(tour->currentPage()->title().isEmpty());
        CHECK_FALSE(tour->currentPage()->findChild<QLabel*>()->text().isEmpty());
        if (tour->nextId() < 0)
            break;
    }
    CHECK(pages == 5);
    tour->button(QWizard::FinishButton)->click();
    CHECK_FALSE(tour->isVisible());
}

TEST_CASE("it can be used with the keyboard, with a screen reader and in Spanish") {
    const auto report = test_support::checkDialog("tour");

    CHECK(report.problems == "");
    CHECK(report.controls > 0);
}
