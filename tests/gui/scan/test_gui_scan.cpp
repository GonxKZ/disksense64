#include <doctest/doctest.h>

#include <QByteArray>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include "tests/gui/support/gui_support.h"
#include "tests/support/test_support.h"

TEST_CASE("two folders scanned one after the other are both exported") {
    // With the first index the second scan crashed
    test_support::TemporaryFolder folder;
    test_support::setVariable("XDG_DATA_HOME", (folder.path() / "data").string());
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

TEST_CASE("the name of a file cannot add another one to what is exported") {
    test_support::TemporaryFolder folder;
    test_support::setVariable("XDG_DATA_HOME", (folder.path() / "data").string());
    const auto files = folder.path() / "files";
    test_support::writeFile(files / R"(a","size":0},{"path":"b)", "mine");
    MainWindow window;
    test_support::scanFolder(window, files);

    for (const char* name : {"list.json", "list.csv"}) {
        test_support::answerFileDialog(folder.path() / name);
        test_support::menuEntry(window, "&Export Results...")->trigger();
    }

    const auto json = QByteArray::fromStdString(test_support::readFile(folder.path() / "list.json"));
    const QJsonArray entries = QJsonDocument::fromJson(json).array();
    REQUIRE(entries.size() == 1);
    CHECK(entries[0]["path"].toString().toStdString() == files.string() + R"(/a","size":0},{"path":"b)");
    CHECK(test_support::readFile(folder.path() / "list.csv") ==
          "path,size\n\"" + files.string() + R"(/a"",""size"":0},{""path"":""b",4)" + "\n");
}
