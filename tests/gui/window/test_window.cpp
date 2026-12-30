#include <doctest/doctest.h>

#include <QSignalSpy>
#include <QStatusBar>
#include <QTabBar>
#include <QTabWidget>
#include <QTest>

#include "tests/gui/support/gui_support.h"

using test_support::Scene;
using State = ScanService::State;

// A folder that takes long to scan, for the tests that do something in the middle. It is only created once
static const std::filesystem::path& slowFolder() {
    static const test_support::TemporaryFolder folder;
    [[maybe_unused]] static const bool isCreated = (test_support::createSlowFolder(folder.path()), true);
    return folder.path();
}

static void scan(Scene& scene, const std::filesystem::path& folder) {
    scene.window.scan(test_support::toQString(folder));
}

static std::string statusBar(const Scene& scene) { return scene.window.statusBar()->currentMessage().toStdString(); }

TEST_CASE("nothing of the window is left when it closes") {
    {
        const Scene scene;
    }

    for (const QWidget* widget : QApplication::allWidgets())
        FAIL_CHECK("there is still a " << widget->metaObject()->className());
}

TEST_CASE("each tab opens with a click") {
    Scene scene;
    scene.window.show();
    const auto* tabs = scene.window.findChild<QTabWidget*>();
    REQUIRE(tabs->count() == TAB_COUNT);

    for (int i = tabs->count() - 1; i >= 0; --i) {
        CAPTURE(tabs->tabText(i).toStdString());
        QTest::mouseClick(tabs->tabBar(), Qt::LeftButton, {}, tabs->tabBar()->tabRect(i).center());
        CHECK(tabs->currentIndex() == i);
        CHECK(tabs->currentWidget()->isVisible());
        QCoreApplication::processEvents();
    }
}

TEST_CASE("after scanning a folder with a very long name, no tab widens the window") {
    Scene scene;
    const auto folder = scene.files / std::string(250, 'a') / std::string(250, 'b');
    test_support::writeFile(folder / "one.bin", "mine");
    scene.window.show();
    const int before = scene.window.width();

    test_support::scanFolder(scene, folder);
    test_support::waitUntil([&] { return scene.services.tasks.children().isEmpty(); });

    auto* tabs = scene.window.findChild<QTabWidget*>();
    for (int i = 0; i < tabs->count(); ++i) {
        CAPTURE(tabs->tabText(i).toStdString());
        tabs->setCurrentIndex(i);
        QCoreApplication::processEvents();
        CHECK(scene.window.width() == before);
    }
}

TEST_CASE("the line at the bottom says how the scan goes and how it has ended") {
    Scene scene;
    test_support::writeFile(scene.files / "one.bin", "mine");
    CHECK(statusBar(scene) == "");

    scan(scene, slowFolder());
    test_support::waitUntil([&] { return statusBar(scene).starts_with("Scanning: "); });
    scan(scene, scene.files);
    CHECK(statusBar(scene) == "Another scan is in progress. Cancel it or wait until it ends.");
    QAction* cancel = test_support::menuEntry(scene.window, "Cancel Scan");
    REQUIRE(cancel->isEnabled());
    cancel->trigger();
    CHECK_FALSE(cancel->isEnabled());
    test_support::waitUntil([&] { return scene.services.scan.state() == State::Idle; });
    CHECK(statusBar(scene) == doctest::Contains("Cancelled: "));

    test_support::scanFolder(scene, scene.files);
    CHECK(statusBar(scene) == "Finished: 1 file, 4 bytes in " + scene.files.string());

    // What a menu does when the pointer goes over one of its entries
    test_support::menuEntry(scene.window, "Settings...")->showStatusText(&scene.window);
    CHECK(statusBar(scene) == "Finished: 1 file, 4 bytes in " + scene.files.string());
}

TEST_CASE("another scan can begin right after cancelling one, before that one has stopped") {
    Scene scene;
    for (int i = 0; i < 40; ++i)
        test_support::writeFile(scene.files / std::to_string(i), "mine");
    QSignalSpy finished(&scene.services.scan, &ScanService::finished);
    scan(scene, slowFolder());
    QTest::qWait(30);
    REQUIRE(scene.services.scan.state() == State::Scanning);

    test_support::menuEntry(scene.window, "Cancel Scan")->trigger();
    REQUIRE(scene.services.scan.state() == State::Cancelling);
    scan(scene, scene.files);

    test_support::waitUntil([&] { return finished.count() == 2; });
    CHECK(finished[0][0].value<ScanSummary>().outcome == ScanSummary::Outcome::Cancelled);
    CHECK(statusBar(scene) == "Finished: 40 files, 160 bytes in " + scene.files.string());
}

TEST_CASE("the window closes with a scan, a search and a chart in progress") {
    for (int i = 0; i < 10; ++i) {
        Scene scene;
        scene.window.show();
        scan(scene, slowFolder());
        const auto before = scene.services.tasks.children().size();
        for (const auto& [tab, start] : {std::pair("top_files", "Analyze Top Files"),
                                         {"residue", "Analyze"},
                                         {"visualization", "Generate Visualization"}}) {
            test_support::writeFolder(scene.tab(tab), slowFolder());
            test_support::button(scene.tab(tab), start)->click();
        }
        CHECK(scene.services.tasks.children().size() == before + 3);
        QTest::qWait(i * 20);
        if (i % 2 == 0)
            test_support::menuEntry(scene.window, "Cancel Scan")->trigger();
        scene.window.close();
    }
}

TEST_CASE("the entries of the menu do what they say") {
    Scene scene;
    test_support::writeFile(scene.files / "one.bin", "mine");
    scene.window.show();

    test_support::answerFileDialog(scene.files);
    test_support::menuEntry(scene.window, "Scan Directory...")->trigger();
    test_support::waitUntil([&] { return statusBar(scene) == "Finished: 1 file, 4 bytes in " + scene.files.string(); });

    test_support::menuEntry(scene.window, "Exit")->trigger();
    CHECK_FALSE(scene.window.isVisible());
}
