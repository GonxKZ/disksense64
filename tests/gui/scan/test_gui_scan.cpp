#include <doctest/doctest.h>

#include <QByteArray>
#include <QJsonArray>
#include <QJsonDocument>

#include "tests/gui/support/gui_support.h"
#include "tests/support/test_support.h"

TEST_CASE("two folders scanned one after the other are both exported") {
    // With the first index the second scan crashed
    test_support::TemporaryFolder folder;
    for (int i = 0; i < 40; ++i)
        test_support::writeFile(folder.path() / "first" / (std::to_string(i) + ".txt"), std::string(200 + i, 'a'));
    for (int i = 0; i < 3; ++i)
        test_support::writeFile(folder.path() / "second" / (std::to_string(i) + ".txt"), std::string(5000, 'b'));
    MainWindow window;

    test_support::scanFolder(window, folder.path() / "first");
    test_support::scanFolder(window, folder.path() / "second");
    test_support::answerFileDialog(folder.path() / "files.json");
    test_support::menuEntry(window, "&Export Results...")->trigger();

    const auto json = QByteArray::fromStdString(test_support::readFile(folder.path() / "files.json"));
    CHECK(QJsonDocument::fromJson(json).array().size() == 43);
}
