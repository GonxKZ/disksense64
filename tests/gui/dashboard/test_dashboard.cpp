#include <doctest/doctest.h>

#include <QGroupBox>
#include <QLabel>
#include <QSysInfo>
#include <QTableWidget>

#include "tabs/dashboard/system_info.h"
#include "tests/gui/support/page_check.h"

using test_support::Scene;

static const QLabel* statistics(const Scene& scene) {
    for (const QGroupBox* group : scene.tab("dashboard").findChildren<QGroupBox*>()) {
        if (group->title() == "Quick Statistics")
            return group->findChild<QLabel*>();
    }
    FAIL("there are no statistics");
    return nullptr;
}

static QTableWidget& recentScans(const Scene& scene) { return *scene.tab("dashboard").findChild<QTableWidget*>(); }

static QStringList row(const QTableWidget& table, int which) {
    QStringList cells;
    for (int column = 0; column < table.columnCount(); ++column)
        cells << (table.item(which, column) ? table.item(which, column)->text() : QString());
    return cells;
}

TEST_CASE("without scans there is no figure, and it says that there are none") {
    const Scene scene;

    CHECK(statistics(scene)->text() == "There are no scans yet.");
    CHECK(recentScans(scene).rowCount() == 0);
}

TEST_CASE("after scanning a folder with 7 files, it says 7 and the folder") {
    Scene scene;
    for (int i = 0; i < 7; ++i)
        test_support::writeFile(scene.files / std::to_string(i), std::string(1024, 'a'));

    test_support::scanFolder(scene, scene.files);

    const QString folder = test_support::toQString(scene.files);
    CHECK(statistics(scene)->text() == "Finished: 7 files, 7.0 kB in " + folder);
    REQUIRE(recentScans(scene).rowCount() == 1);
    CHECK(row(recentScans(scene), 0).mid(1) == QStringList{folder, "Finished", "7", "7.0 kB"});
}

TEST_CASE("the last scan goes first, and one that fails has no figures") {
    Scene scene;
    test_support::writeFile(scene.files / "one.bin", "mine");
    test_support::scanFolder(scene, scene.files);

    test_support::scanFolder(scene, scene.folder.path() / "missing");

    REQUIRE(recentScans(scene).rowCount() == 2);
    CHECK(row(recentScans(scene), 0).mid(2) == QStringList{"Failed", "", ""});
    CHECK(row(recentScans(scene), 1).mid(2) == QStringList{"Finished", "1", "4 bytes"});
    CHECK_FALSE(statistics(scene)->text().contains("0 files"));
}

TEST_CASE("the name of a folder is read as it is") {
    Scene scene;
    const auto folder = scene.files / "<h1>photos\n2023";
    std::filesystem::create_directories(folder);

    test_support::scanFolder(scene, folder);

    CHECK(recentScans(scene).item(0, 1)->text().endsWith("<h1>photos?2023"));
    CHECK(statistics(scene)->text().endsWith("<h1>photos?2023"));
    CHECK(statistics(scene)->textFormat() == Qt::PlainText);
}

TEST_CASE("its buttons scan, open the settings and export") {
    Scene scene;
    test_support::writeFile(scene.files / "one.bin", "mine");
    const QWidget& dashboard = scene.tab("dashboard");

    test_support::answerFileDialog(scene.files);
    test_support::button(dashboard, "Scan Directory")->click();
    test_support::waitUntil([&] { return recentScans(scene).rowCount() == 1; });

    test_support::answerFileDialog(scene.folder.path() / "list.csv");
    test_support::button(dashboard, "Export Results")->click();
    test_support::waitUntil([&] { return std::filesystem::exists(scene.folder.path() / "list.csv"); });

    test_support::button(dashboard, "Settings")->click();
    CHECK(test_support::openDialog(scene.window, "Settings"));
}

TEST_CASE("the memory that Linux gives back when it is asked for counts as free") {
    const MemoryInfo info = readMemoryInfo("MemTotal:       16270820 kB\n"
                                           "MemFree:          500000 kB\n"
                                           "MemAvailable:    9000000 kB\n"
                                           "Buffers:          100000 kB\n");

    CHECK(info.total == 16270820ULL * 1024);
    CHECK(info.available == 9000000ULL * 1024);
    CHECK(readMemoryInfo("").total == 0);
}

TEST_CASE("it can be used with the keyboard, with a screen reader and in Spanish") {
    const auto report = test_support::checkTab("dashboard",
                                               [](Scene& scene, QWidget&) {
                                                   test_support::writeFile(scene.files / "one.bin", "mine");
                                                   test_support::scanFolder(scene, scene.files);
                                               },
                                               {.data = {QSysInfo::prettyProductName(), processorName()}});

    CHECK(report.problems == "");
    CHECK(report.controls == 4);
}
