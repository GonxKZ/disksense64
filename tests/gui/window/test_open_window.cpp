// What the program does when it starts
#include <doctest/doctest.h>

#include "dialogs/welcome/welcome_dialog.h"
#include "platform/i18n.h"
#include "tests/gui/support/gui_support.h"
#include "window/open_window.h"

// What main() creates before the window, over a data folder and settings that nobody else uses
struct Program {
    test_support::TemporaryFolder folder;
    Services services{folder.path() / "data", test_support::toQString(folder.path() / "settings.conf")};
    I18nManager language;
};

TEST_CASE("the window opens in the language of the settings") {
    Program program;
    REQUIRE(program.services.preferences.setLanguage("es"));

    const auto window = openWindow(program.services, program.language);

    CHECK(window->isVisible());
    CHECK(test_support::menuEntry(*window, "Salir")->isEnabled());
}

TEST_CASE("the welcome opens with the window until somebody asks not to see it again") {
    Program program;
    CHECK(openWindow(program.services, program.language)->findChild<WelcomeDialog*>());

    REQUIRE(program.services.preferences.setShowsWelcome(false));

    CHECK_FALSE(openWindow(program.services, program.language)->findChild<WelcomeDialog*>());
}
