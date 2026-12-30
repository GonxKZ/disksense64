#include <doctest/doctest.h>

#include <algorithm>

#include <QLineEdit>
#include <QSpinBox>

#include "tests/gui/support/page_check.h"

namespace fs = std::filesystem;
using test_support::button;
using test_support::Scene;

// Writes the folder down, looks for what is left over in it and gives what the panel says
static std::string analyze(const Scene& scene) {
    const QWidget& tab = scene.tab("residue");
    test_support::writeFolder(tab, scene.files);
    button(tab, "Analyze")->click();
    CHECK_FALSE(button(tab, "Analyze")->isEnabled());
    test_support::waitUntil([&] { return button(tab, "Analyze")->isEnabled(); });
    return test_support::results(tab);
}

TEST_CASE("Analyze lists what is left over, and the two buttons that move files are off") {
    test_support::setVariable("DISKSENSE_ALLOW_DELETE", "1");
    const Scene scene;
    const fs::path file = scene.files / "old.log";
    test_support::writeFile(file, "mine");
    fs::create_directories(scene.files / "empty");
    const auto before = test_support::readTree(scene.files);
    const QWidget& tab = scene.tab("residue");

    const std::string found = analyze(scene);

    CHECK(found == doctest::Contains("[FILE] " + file.string() + " (4 bytes)"));
    CHECK(found == doctest::Contains("[DIR]  " + (scene.files / "empty").string()));
    CHECK(test_support::progress(tab) == "Candidates: 2, potential cleanup: 4 bytes");
    for (const char* name : {"Apply Cleanup", "Undo Cleanup..."}) {
        CAPTURE(name);
        REQUIRE_FALSE(button(tab, name)->isEnabled());
        CHECK(button(tab, name)->toolTip().toStdString() == doctest::Contains("docs/guia/limpieza.md"));
        button(tab, name)->click();
    }
    CHECK(test_support::readTree(scene.files) == before);
}

TEST_CASE("Analyze shows the name of a file as it is") {
    const Scene scene;
    const fs::path file = scene.files / "<h1>factura%2.tmp";
    test_support::writeFile(file, "mine");

    CHECK(analyze(scene) == doctest::Contains("[FILE] " + file.string() + " (4 bytes)"));
}

TEST_CASE("a folder that cannot be opened is not an empty folder") {
    test_support::checkUnreadableFolders("residue", "Analyze");
}

TEST_CASE("each option changes what is found") {
    const Scene scene;
    test_support::writeFile(scene.files / "new.tmp", "mine");
    test_support::writeFile(scene.files / "old.bak", "mine");
    fs::last_write_time(scene.files / "old.bak", fs::file_time_type::clock::now() - std::chrono::hours(24 * 10));
    fs::create_directories(scene.files / "empty");
    const QWidget& tab = scene.tab("residue");

    test_support::field<QLineEdit>(tab, "Extensions:").setText(".bak, .tmp");
    test_support::checkBox(tab, "Remove Empty Directories")->click();
    analyze(scene);
    CHECK(test_support::progress(tab) == "Candidates: 2, potential cleanup: 8 bytes");

    test_support::field<QSpinBox>(tab, "Older than (days):").setValue(5);
    CHECK(analyze(scene) == doctest::Contains("old.bak"));
    CHECK(test_support::progress(tab) == "Candidates: 1, potential cleanup: 4 bytes");
}

TEST_CASE("with very many files it lists the largest ones and says how many are left") {
    const Scene scene;
    for (int i = 0; i < 1200; ++i)
        test_support::writeFile(scene.files / (std::to_string(i) + ".tmp"), "mine");
    test_support::writeFile(scene.files / "largest.tmp", std::string(5000, 'a'));

    const std::string found = analyze(scene);

    CHECK(std::count(found.begin(), found.end(), '\n') == 1000);
    CHECK(found == doctest::Contains("largest.tmp (4.9 kB)"));
    CHECK(found == doctest::Contains("And 201 more"));
}

TEST_CASE("it can be used with the keyboard, with a screen reader and in Spanish") {
    const auto useIt = [](Scene& scene, QWidget& tab) {
        test_support::writeFile(scene.files / "old.log", "mine");
        fs::create_directories(scene.files / "empty");
        test_support::writeFolder(tab, scene.files);
        button(tab, "Analyze")->click();
        test_support::waitUntil([&] { return button(tab, "Analyze")->isEnabled(); });
    };
    const auto report = test_support::checkTab(
        "residue", useIt, {.readLater = {"Extensions:", "Older than (days):", "Remove Empty Directories"}});

    CHECK(report.problems == "");
    CHECK(report.controls == 9);
}
