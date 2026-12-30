// What some parts of the window do. Only for a review
#include <doctest/doctest.h>

#include <iostream>
#include <set>

#include <QImage>
#include <QTest>

#include "modules/frontend/widgets/chart_widget.h"
#include "tests/gui/support/gui_support.h"

TEST_CASE("the line of the trends with one scan and with two") {
    test_support::Scene scene;
    scene.window.show();
    scene.window.showTab("trends");
    test_support::writeFile(scene.files / "one.bin", "mine");
    auto* chart = scene.tab("trends").findChild<ChartWidget*>();
    const auto points = [&] { return scene.tab("trends").findChild<Chart*>()->data().count(); };
    for (int scans = 1; scans <= 2; ++scans) {
        test_support::scanFolder(scene, scene.files);
        scene.window.showTab("trends");
        test_support::waitUntil([&] { return points() == scans; });
        QTest::qWait(300);
        const QImage drawn = chart->grab().toImage();
        std::set<QRgb> colours;
        for (int y = 0; y < drawn.height(); ++y) {
            for (int x = 0; x < drawn.width(); ++x)
                colours.insert(drawn.pixel(x, y));
        }
        std::cout << "points: " << points() << ", colours in the drawing: " << colours.size()
                  << std::endl;
        test_support::writeFile(scene.files / "two.bin", "mine");
    }
}
