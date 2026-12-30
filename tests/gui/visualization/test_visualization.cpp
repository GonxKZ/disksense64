#include <doctest/doctest.h>

#include <algorithm>

#include <QComboBox>
#include <QLineEdit>
#include <QTest>

#include "modules/frontend/widgets/chart_widget.h"
#include "modules/frontend/widgets/sunburst_widget.h"
#include "modules/frontend/widgets/treemap_widget.h"
#include "tests/gui/support/page_check.h"

using test_support::Scene;

static const ChartData& chartOf(const QWidget& tab) { return tab.findChild<Chart*>()->data(); }

// Reads a folder with four files of three types
static QWidget& readFiles(Scene& scene) {
    for (const char* name : {"a.jpg", "b.jpg", "notes.txt", "README"})
        test_support::writeFile(scene.files / name, "mine");
    scene.window.show();
    scene.window.showTab("visualization");
    QWidget& tab = scene.tab("visualization");
    test_support::writeFolder(tab, scene.files);
    test_support::button(tab, "Generate Visualization")->click();
    test_support::waitUntil([&] { return chartOf(tab).count() == 3; });
    return tab;
}

TEST_CASE("each kind of chart is drawn, and changing it does not read the folder again") {
    Scene scene;
    QWidget& tab = readFiles(scene);
    CHECK(test_support::progress(tab) == "Files that have been read: 4");
    std::filesystem::remove_all(scene.files);

    auto* chart = tab.findChild<ChartWidget*>();
    auto& kinds = test_support::field<QComboBox>(tab, "Chart:");
    std::vector<QImage> drawings;
    for (int i = 0; i < kinds.count(); ++i) {
        CAPTURE(kinds.itemText(i).toStdString());
        kinds.setCurrentIndex(i);
        test_support::waitUntil([&] { return chart->chartType() == kinds.itemData(i).toInt(); });
        CHECK(chartOf(tab).count() > 0);
        drawings.push_back(chart->grab().toImage());
        QTest::mouseClick(chart, Qt::LeftButton);
    }
    REQUIRE(drawings.size() > 1);
    CHECK(std::adjacent_find(drawings.begin(), drawings.end()) == drawings.end());
}

TEST_CASE("the sunburst is only there while its box is checked") {
    Scene scene;
    QWidget& tab = readFiles(scene);
    auto* sunburst = tab.findChild<SunburstWidget*>();
    CHECK_FALSE(sunburst->isVisible());

    test_support::checkBox(tab, "Show Sunburst")->click();

    REQUIRE(sunburst->isVisible());
    const QImage drawn = sunburst->grab().toImage();
    sunburst->clear();
    CHECK(sunburst->grab().toImage() != drawn);
}

TEST_CASE("writing the filter asks for nothing, and the chart changes when the person stops") {
    Scene scene;
    QWidget& tab = readFiles(scene);
    auto& filter = test_support::field<QLineEdit>(tab, "Filter:");
    const auto windows = QApplication::topLevelWidgets().size();
    const auto tasks = scene.services.tasks.children().size();

    for (const Qt::Key key : {Qt::Key_J, Qt::Key_P, Qt::Key_G})
        QTest::keyClick(&filter, key);

    CHECK(filter.text().toStdString() == "jpg");
    CHECK(scene.services.tasks.children().size() == tasks); // No chart is being prepared yet
    test_support::waitUntil([&] { return chartOf(tab).count() == 1; });
    CHECK(chartOf(tab).dataPoints().first().label.toStdString() == "jpg");
    CHECK(QApplication::topLevelWidgets().size() == windows);
}

TEST_CASE("a folder that cannot be opened is not an empty folder") {
    test_support::checkUnreadableFolders("visualization", "Generate Visualization");
}

TEST_CASE("the map shows the last folder that has been scanned") {
    Scene scene;
    test_support::writeFile(scene.files / "one" / "a.bin", "mine");
    test_support::writeFile(scene.files / "one" / "b.bin", "mine");
    test_support::writeFile(scene.files / "two" / "c.bin", "mine");
    const auto* map = scene.tab("visualization").findChild<TreemapWidget*>();
    CHECK_FALSE(map->hasTreemap());

    test_support::scanFolder(scene, scene.files / "one");
    test_support::waitUntil([&] { return map->nodeCount() == 3; }); // The folder and its two files

    test_support::scanFolder(scene, scene.files / "two");
    test_support::waitUntil([&] { return map->nodeCount() == 2; });
}

TEST_CASE("it can be used with the keyboard, with a screen reader and in Spanish") {
    const auto report = test_support::checkTab("visualization", [](Scene& scene, QWidget& tab) {
        test_support::writeFile(scene.files / "a.jpg", "mine");
        test_support::checkBox(tab, "Show Sunburst")->click();
        test_support::writeFolder(tab, scene.files);
        test_support::button(tab, "Generate Visualization")->click();
        test_support::waitUntil([&] { return chartOf(tab).count() == 1; });
    });

    CHECK(report.problems == "");
    CHECK(report.controls == 6);
}
