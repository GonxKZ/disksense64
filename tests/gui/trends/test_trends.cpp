#include <doctest/doctest.h>

#include <QLabel>

#include "modules/frontend/widgets/chart_widget.h"
#include "tabs/trends/scan_history.h"
#include "tests/gui/support/page_check.h"

namespace fs = std::filesystem;
using test_support::Scene;

static std::string title(const Scene& scene) { return scene.tab("trends").findChild<QLabel*>()->text().toStdString(); }

static std::vector<double> points(const Scene& scene) {
    std::vector<double> values;
    for (const ChartData::DataPoint& point : scene.tab("trends").findChild<Chart*>()->data().dataPoints())
        values.push_back(point.value);
    return values;
}

static ScanSummary summaryOf(const QString& folder, quint64 bytes) {
    ScanSummary summary;
    summary.folder = folder;
    summary.bytes = bytes;
    summary.ended = QDateTime::currentDateTime();
    return summary;
}

TEST_CASE("without scans it says so") {
    const Scene scene;
    test_support::waitUntil([&] { return !title(scene).empty(); });

    CHECK(title(scene) == "There are no scans yet.");
    CHECK(points(scene).empty());
}

TEST_CASE("the scans of a folder are not added to those of another one") {
    Scene scene;
    const fs::path first = scene.files / "<b>first\nof all";
    const fs::path second = scene.files / "second";
    test_support::writeFile(first / "one.bin", std::string(100, 'a'));
    test_support::writeFile(second / "one.bin", std::string(1000, 'a'));

    test_support::scanFolder(scene, first);
    test_support::waitUntil([&] { return points(scene) == std::vector<double>{100}; });
    test_support::scanFolder(scene, second);
    test_support::waitUntil([&] { return points(scene) == std::vector<double>{1000}; });
    test_support::writeFile(first / "two.bin", std::string(50, 'a'));
    test_support::scanFolder(scene, first);

    test_support::waitUntil([&] { return points(scene) == std::vector<double>{100, 150}; });
    CHECK(title(scene) == "Size of " + scene.files.string() + "/<b>first?of all in each scan");
}

TEST_CASE("a cancelled scan does not count") {
    Scene scene;
    const fs::path slow = scene.folder.path() / "slow";
    test_support::createSlowFolder(slow);
    test_support::writeFile(scene.files / "one.bin", "mine");

    scene.window.scan(test_support::toQString(slow));
    scene.services.scan.cancel();
    test_support::waitUntil([&] { return scene.services.scan.state() == ScanService::State::Idle; });
    test_support::scanFolder(scene, scene.files);

    test_support::waitUntil([&] { return points(scene) == std::vector<double>{4}; });
    CHECK(test_support::readFile(scene.services.dataFolder / "snapshots.json").find("slow") == std::string::npos);
}

TEST_CASE("the scans that the program saved before, without their folder, stay in the file but not in the chart") {
    const test_support::TemporaryFolder folder;
    const fs::path file = folder.path() / "new" / "snapshots.json";
    test_support::writeFile(file, R"([{"total": 7, "ts": "2025-09-01T10:00:00"}])");

    CHECK(lastFolderHistory(file).empty());
    REQUIRE(addToHistory(file, summaryOf("/data", 5'000'000'000)));

    const auto points = lastFolderHistory(file);
    REQUIRE(points.size() == 1);
    CHECK(points[0].bytes == 5'000'000'000);
    CHECK(points[0].ended.secsTo(QDateTime::currentDateTime()) < 60);
    CHECK(test_support::readFile(file) == doctest::Contains("2025-09-01T10:00:00"));
}

TEST_CASE("a file that cannot be read is not replaced, and a folder that cannot be written is an error") {
    const test_support::TemporaryFolder folder;
    const fs::path file = folder.path() / "snapshots.json";
    test_support::writeFile(file, R"([{"folder": "/data", "tot)");

    CHECK_FALSE(addToHistory(file, summaryOf("/data", 1)));
    CHECK(test_support::readFile(file) == R"([{"folder": "/data", "tot)");
    CHECK_FALSE(addToHistory(file / "inside a file" / "snapshots.json", summaryOf("/data", 1)));
    // Without a home there is no data folder
    CHECK_FALSE(addToHistory({}, summaryOf("/data", 1)));
}

TEST_CASE("if a scan cannot be saved, the tab says it") {
    Scene scene;
    test_support::writeFile(scene.services.dataFolder / "snapshots.json", "not JSON");
    test_support::writeFile(scene.files / "one.bin", "mine");
    test_support::waitUntil([&] { return !title(scene).empty(); });

    test_support::scanFolder(scene, scene.files);

    test_support::waitUntil([&] { return title(scene) == "The scan could not be saved, so it is not here."; });
}

TEST_CASE("its texts are in Spanish and its button can be reached with the tabulator") {
    const auto report = test_support::checkTab("trends", [](Scene& scene, QWidget& tab) {
        test_support::writeFile(scene.files / "one.bin", "mine");
        test_support::scanFolder(scene, scene.files);
        // The window has another tab like this one, and both save the scan
        test_support::waitUntil([&] { return tab.findChild<Chart*>()->data().count() > 0; });
    });

    CHECK(report.problems == "");
    CHECK(report.controls == 1);
}
