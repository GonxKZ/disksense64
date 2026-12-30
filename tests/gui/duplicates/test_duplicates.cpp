#include <doctest/doctest.h>

#include <QStatusBar>
#include <QTabWidget>
#include <QTest>

#include "modules/frontend/widgets/folder_picker.h"
#include "tests/gui/support/page_check.h"

using test_support::button;
using test_support::Scene;

TEST_CASE("Start Scan scans the folder that is written, without asking for another one") {
    Scene scene;
    for (int i = 0; i < 7; ++i)
        test_support::writeFile(scene.files / std::to_string(i), std::string(1024, 'a'));
    const QWidget& tab = scene.tab("duplicates");
    test_support::writeFolder(tab, scene.files);

    button(tab, "Start Scan")->click();
    CHECK(scene.services.scan.state() == ScanService::State::Scanning);
    test_support::waitForProgress(tab, "Finished");

    CHECK(test_support::results(tab) == doctest::Contains("Finished: 7 files, 7.0 kB in " + scene.files.string()));
}

TEST_CASE("without a folder, Start Scan asks for one and writes it down") {
    Scene scene;
    test_support::writeFile(scene.files / "one.bin", "mine");
    const QWidget& tab = scene.tab("duplicates");
    test_support::writeFolder(tab, "");

    test_support::answerFileDialog(scene.files);
    button(tab, "Start Scan")->click();
    test_support::waitForProgress(tab, "Finished");

    CHECK(tab.findChild<FolderPicker*>()->folder().toStdString() == scene.files.string());
}

TEST_CASE("a scan that begins in the menu is shown here") {
    Scene scene;
    test_support::writeFile(scene.files / "one.bin", "mine");
    auto* tabs = scene.window.findChild<QTabWidget*>();
    tabs->setCurrentIndex(tabs->indexOf(&scene.tab("duplicates")) + 1);

    test_support::answerFileDialog(scene.files);
    test_support::menuEntry(scene.window, "Scan Directory...")->trigger();
    test_support::waitForProgress(scene.tab("duplicates"), "Finished");

    CHECK(tabs->currentWidget() == &scene.tab("duplicates"));
    CHECK(test_support::results(scene.tab("duplicates")) == doctest::Contains("Finished: 1 file, 4 bytes in "));
}

TEST_CASE("a scan of another tab is not shown here") {
    Scene scene;
    test_support::writeFile(scene.files / "one.bin", "mine");

    REQUIRE(scene.services.scan.start({test_support::toQString(scene.files), "automation"}));
    test_support::waitUntil([&] { return scene.services.scan.state() == ScanService::State::Idle; });

    CHECK(test_support::results(scene.tab("duplicates")) == "");
    CHECK(test_support::progress(scene.tab("duplicates")) == "Ready");
}

TEST_CASE("a cancelled scan says that it is cancelled, and another one can begin") {
    Scene scene;
    const auto slow = scene.folder.path() / "slow";
    test_support::createSlowFolder(slow);
    test_support::writeFile(scene.files / "one.bin", "mine");
    const QWidget& tab = scene.tab("duplicates");
    scene.window.scan(test_support::toQString(slow));
    CHECK_FALSE(button(tab, "Start Scan")->isEnabled());

    button(tab, "Cancel")->click();
    test_support::waitForProgress(tab, "Cancelled");

    CHECK(test_support::results(tab) == doctest::Contains("Cancelled: "));
    CHECK(test_support::results(tab).find("Finished") == std::string::npos);
    test_support::writeFolder(tab, scene.files);
    button(tab, "Start Scan")->click();
    test_support::waitForProgress(tab, "Finished");
    CHECK(test_support::results(tab) == doctest::Contains("Finished: 1 file, "));
}

TEST_CASE("until a cancelled scan stops, the tab and the window say that it is being cancelled") {
    Scene scene;
    test_support::writeFile(scene.files / "one.bin", "mine");
    scene.window.scan(test_support::toQString(scene.files));

    scene.services.scan.cancel();
    // What its clock does while the thread that scans has not stopped
    emit scene.services.scan.progressed(7, 7);

    CHECK(test_support::progress(scene.tab("duplicates")) == "Cancelling the scan...");
    CHECK(scene.window.statusBar()->currentMessage() == "Cancelling the scan...");
}

TEST_CASE("a scan that begins during a search for duplicates takes its line of progress") {
    Scene scene;
    const auto slow = scene.folder.path() / "slow";
    test_support::createSlowFolder(slow);
    const QWidget& tab = scene.tab("duplicates");

    button(tab, "Find Duplicates")->click();
    scene.window.scan(test_support::toQString(slow));
    test_support::waitUntil([&] { return scene.services.tasks.children().isEmpty(); });

    CHECK(test_support::progress(tab) == doctest::Contains("Scanning: "));
    CHECK_FALSE(button(tab, "Find Duplicates")->isEnabled());
}

TEST_CASE("a folder that the settings leave out is not an empty folder either") {
    Scene scene;
    test_support::writeFile(scene.files / "one.bin", "mine");
    scene.services.preferences.setScanFilters({{test_support::toQString(scene.files)}, {}, 0, 0});

    test_support::scanFolder(scene, scene.files);

    CHECK(test_support::results(scene.tab("duplicates")) ==
          doctest::Contains("Finished: 0 files, 0 bytes in " + scene.files.string() +
                            ", without what the settings leave out"));
}

TEST_CASE("a folder that cannot be opened is not an empty folder") {
    Scene scene;
    const QWidget& tab = scene.tab("duplicates");

    test_support::scanFolder(scene, scene.folder.path() / "missing");

    CHECK(test_support::progress(tab) == "Failed");
    CHECK(test_support::results(tab) == doctest::Contains("could not be scanned: No such file or directory"));
}

TEST_CASE("with two equal files, the search says that it is not finished and Apply Action is off") {
    test_support::setVariable("DISKSENSE_ALLOW_DELETE", "1");
    Scene scene;
    test_support::writeFile(scene.files / "one.bin", std::string(5000, 'a'));
    test_support::writeFile(scene.files / "two.bin", std::string(5000, 'a'));
    const auto before = test_support::readTree(scene.files);
    const QWidget& tab = scene.tab("duplicates");
    test_support::scanFolder(scene, scene.files);

    button(tab, "Find Duplicates")->click();
    test_support::waitUntil([&] { return button(tab, "Find Duplicates")->isEnabled(); });

    CHECK(test_support::results(tab) == doctest::Contains("docs/guia/duplicados.md"));
    QPushButton* apply = button(tab, "Apply Action");
    REQUIRE_FALSE(apply->isEnabled());
    CHECK(apply->toolTip().toStdString() == doctest::Contains("docs/guia/duplicados.md"));
    apply->click();
    CHECK(test_support::readTree(scene.files) == before);
}

TEST_CASE("it can be used with the keyboard, with a screen reader and in Spanish") {
    const auto useIt = [](Scene& scene, QWidget& tab) {
        test_support::writeFile(scene.files / "one.bin", "mine");
        test_support::scanFolder(scene, scene.files);
        button(tab, "Find Duplicates")->click();
        test_support::waitUntil([&] { return button(tab, "Find Duplicates")->isEnabled(); });
    };
    const auto report = test_support::checkTab("duplicates", useIt, {.readLater = {"Min size (KB):"}});

    CHECK(report.problems == "");
    // The folder and its button, the size, the box that watches, the three actions and the panel
    CHECK(report.controls == 8);
}
