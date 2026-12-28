#include <doctest/doctest.h>

#include <QApplication>
#include <QPlainTextEdit>

#include "tests/gui/support/gui_support.h"
#include "theme/theme.h"

TEST_CASE("the panels of results have light text on a dark background") {
    qApp->setStyleSheet(darkTheme());
    MainWindow window;
    window.show();

    const auto panels = window.findChildren<QPlainTextEdit*>();
    REQUIRE_FALSE(panels.isEmpty());
    for (auto* panel : panels) {
        const QColor background = panel->grab().toImage().pixelColor(panel->rect().center());
        const QColor text = panel->palette().color(QPalette::Text);
        CHECK(background.lightness() < 50);
        CHECK(text.lightness() > 200);
    }
}
