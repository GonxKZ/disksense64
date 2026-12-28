#include <doctest/doctest.h>

#include <QByteArray>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTest>

#include "platform/util/paths.h"
#include "tests/gui/support/gui_support.h"
#include "tests/support/test_support.h"

TEST_CASE("the total of a scan is saved in the data folder") {
    const auto saved = platform::data_folder() / "snapshots.json";
    test_support::TemporaryFolder folder;
    test_support::writeFile(folder.path() / "one.bin", std::string(1000, 'a'));
    test_support::writeFile(folder.path() / "two.bin", std::string(500, 'b'));
    MainWindow window;

    test_support::answerFileDialog(folder.path());
    test_support::menuEntry(window, "&Scan Directory...")->trigger();
    test_support::waitForScan(window);

    REQUIRE(QTest::qWaitFor([&] { return std::filesystem::exists(saved); }));
    const auto totals = QJsonDocument::fromJson(QByteArray::fromStdString(test_support::readFile(saved))).array();
    REQUIRE(totals.size() == 1);
    CHECK(totals.first()["total"].toInt() == 1500);
}
