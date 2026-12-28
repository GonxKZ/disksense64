#include <doctest/doctest.h>

#include <QCoreApplication>

#include "platform/i18n.h"
#include "ui/onboardingdialog.h"

TEST_CASE("choosing English translates the welcome window") {
    I18nManager languages;
    REQUIRE(languages.loadLanguage("en"));

    CHECK(OnboardingDialog().windowTitle() == "Welcome to DiskSense64");
}

TEST_CASE("choosing Spanish loads the Spanish texts") {
    I18nManager languages;
    REQUIRE(languages.loadLanguage("es"));

    CHECK(QCoreApplication::translate("MainWindow", "Guided Tour...") == "Tour guiado...");
    CHECK(OnboardingDialog().windowTitle() == "Bienvenido a DiskSense64");
}
