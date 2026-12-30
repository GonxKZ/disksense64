#include <doctest/doctest.h>

#include <QApplication>
#include <QPlainTextEdit>

#include "tests/gui/support/gui_support.h"
#include "theme/theme.h"
#include "window/safety_banner.h"

TEST_CASE("the panels of results have light text on a dark background") {
    qApp->setStyleSheet(darkTheme());
    test_support::Scene scene;
    scene.window.show();

    const auto panels = scene.window.findChildren<QPlainTextEdit*>();
    REQUIRE_FALSE(panels.isEmpty());
    for (auto* panel : panels) {
        const QColor background = panel->grab().toImage().pixelColor(panel->rect().center());
        const QColor text = panel->palette().color(QPalette::Text);
        CHECK(background.lightness() < 50);
        CHECK(text.lightness() > 200);
    }
}

TEST_CASE("what is off looks different from what is on, in the tool bar and in the menu") {
    // Other styles put a shadow under the text of what is off, and nobody sees it on a dark background
    QApplication::setStyle("Fusion");
    qApp->setStyleSheet(darkTheme());
    test_support::Scene scene;
    QAction* cancel = test_support::menuEntry(scene.window, "Cancel Scan");
    REQUIRE_FALSE(cancel->isEnabled());

    const QList<QObject*> places = cancel->associatedObjects();
    REQUIRE(places.size() >= 2);
    for (QObject* place : places) {
        CAPTURE(place->metaObject()->className());
        auto* widget = qobject_cast<QWidget*>(place);
        const QImage off = widget->grab().toImage();
        cancel->setEnabled(true);
        CHECK(widget->grab().toImage() != off);
        cancel->setEnabled(false);
    }
}

TEST_CASE("the banner looks different when the files can be deleted for good") {
    qApp->setStyleSheet(darkTheme());
    const auto background = [] {
        SafetyBanner banner;
        banner.resize(900, 40);
        return banner.grab().toImage().pixelColor(895, 20);
    };
    test_support::unsetVariable("DISKSENSE_ALLOW_DELETE");
    const QColor safe = background();

    test_support::setVariable("DISKSENSE_ALLOW_DELETE", "1");

    CHECK(background() != safe);
}
