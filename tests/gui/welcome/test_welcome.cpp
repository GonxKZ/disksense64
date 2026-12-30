#include <doctest/doctest.h>

#include <QPointer>
#include <QStatusBar>

#include "tests/gui/support/page_check.h"

using test_support::Scene;

static QDialog* openWelcome(Scene& scene) {
    scene.window.openDialog("welcome");
    return test_support::openDialog(scene.window, "Welcome to DiskSense64");
}

TEST_CASE("Start scans the folder that is written, and the next time the program begins there") {
    Scene scene;
    test_support::writeFile(scene.files / "one.bin", "mine");
    const QPointer<QDialog> welcome = openWelcome(scene);
    test_support::writeFolder(*welcome, scene.files);

    test_support::button(*welcome, "Start")->click();
    test_support::waitForProgress(scene.tab("duplicates"), "Finished");

    CHECK(welcome.isNull());
    CHECK(test_support::results(scene.tab("duplicates")) == doctest::Contains("Finished: 1 file, "));
    CHECK(scene.services.preferences.startFolder().toStdString() == scene.files.string());
}

TEST_CASE("without a folder, Start asks for one") {
    Scene scene;
    test_support::writeFile(scene.files / "one.bin", "mine");
    const QDialog* welcome = openWelcome(scene);
    test_support::writeFolder(*welcome, "");

    test_support::answerFileDialog(scene.files);
    test_support::button(*welcome, "Start")->click();

    test_support::waitForProgress(scene.tab("duplicates"), "Finished");
    CHECK(test_support::results(scene.tab("duplicates")) == doctest::Contains("Finished: 1 file, "));
}

TEST_CASE("Cancel scans nothing, but it remembers that nobody wants to see this again") {
    Scene scene;
    const QDialog* welcome = openWelcome(scene);

    test_support::checkBox(*welcome, "Show this again when the program starts")->click();
    test_support::button(*welcome, "Cancel")->click();

    CHECK_FALSE(welcome->isVisible());
    CHECK_FALSE(scene.services.preferences.showsWelcome());
    CHECK(scene.services.scan.state() == ScanService::State::Idle);
}

TEST_CASE("if its box cannot be saved, the window says it") {
    Scene scene;
    std::filesystem::create_directories(scene.folder.path() / "settings.conf");

    test_support::checkBox(*openWelcome(scene), "Show this again when the program starts")->click();

    CHECK(scene.window.statusBar()->currentMessage().toStdString() ==
          doctest::Contains("The settings could not be saved in "));
}

TEST_CASE("it can be used with the keyboard, with a screen reader and in Spanish") {
    const auto report = test_support::checkDialog("welcome");

    CHECK(report.problems == "");
    CHECK(report.controls == 5);
}
