#include <doctest/doctest.h>

#include <QCoreApplication>
#include <QLocale>

#include "platform/i18n.h"
#include "tests/gui/support/gui_support.h"

static std::string welcomeTitle() {
    test_support::Scene scene;
    scene.window.openDialog("welcome");
    return scene.window.findChild<QDialog*>()->windowTitle().toStdString();
}

TEST_CASE("the program offers English and the languages that it has a catalogue for") {
    std::vector<std::pair<std::string, std::string>> languages;
    for (const I18nManager::LanguageInfo& language : I18nManager::availableLanguages())
        languages.emplace_back(language.code.toStdString(), language.name.toStdString());

    CHECK(languages == std::vector<std::pair<std::string, std::string>>{{"en", "English"}, {"es", "Español"}});
}

TEST_CASE("choosing Spanish translates every folder of the window, and the numbers too") {
    I18nManager languages;
    REQUIRE(languages.loadLanguage("es"));

    CHECK(languages.currentLanguage() == "es");
    CHECK(welcomeTitle() == "Bienvenido a DiskSense64");
    CHECK(QCoreApplication::translate("MainWindow", "&Cancel Scan") == "&Cancelar el escaneo");
    CHECK(QCoreApplication::translate("modules::frontend::widgets::TreemapWidget", "No data") == "Sin datos");
    CHECK(QLocale().toString(1.5) == "1,5");
}

TEST_CASE("choosing English again, or a language that is not there, goes back to English") {
    I18nManager languages;
    for (const char* code : {"en", "xx", "", "*", "../es"}) {
        CAPTURE(code);
        REQUIRE(languages.loadLanguage("es"));
        CHECK(languages.loadLanguage(code) == (std::string(code) == "en"));
        CHECK(languages.currentLanguage() == "en");
        CHECK(welcomeTitle() == "Welcome to DiskSense64");
        CHECK(QLocale().toString(1.5) == "1.5");
    }
}
