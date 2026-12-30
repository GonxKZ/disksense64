#include <doctest/doctest.h>

#include <QTableWidget>

#include "tests/gui/support/page_check.h"

using test_support::button;
using test_support::Scene;

// Asks for the largest files of the folder and waits for them
static const QTableWidget& analyze(const Scene& scene, const std::filesystem::path& folder) {
    const QWidget& tab = scene.tab("top_files");
    test_support::writeFolder(tab, folder);
    button(tab, "Analyze Top Files")->click();
    test_support::waitUntil([&] { return button(tab, "Analyze Top Files")->isEnabled(); });
    return *tab.findChild<QTableWidget*>();
}

static std::string cell(const QTableWidget& table, int row, int column) {
    REQUIRE(table.item(row, column));
    return table.item(row, column)->text().toStdString();
}

TEST_CASE("the largest file goes first, and its name is read as it is") {
    const Scene scene;
    const auto largest = scene.files / "sub" / "<h1>factura.tmp";
    test_support::writeFile(scene.files / "small.bin", "mine");
    test_support::writeFile(scene.files / "medium.bin", std::string(1024, 'a'));
    test_support::writeFile(largest, std::string(2048, 'a'));

    const QTableWidget& table = analyze(scene, scene.files);

    REQUIRE(table.rowCount() == 3);
    CHECK(cell(table, 0, 0) == "2.0 kB");
    CHECK(cell(table, 0, 1) == largest.string());
    CHECK(cell(table, 0, 2) == "<h1>factura.tmp");
    CHECK(cell(table, 1, 2) == "medium.bin");
    CHECK(cell(table, 2, 2) == "small.bin");
    CHECK(test_support::progress(scene.tab("top_files")) == "Largest files: 3 of 3");
}

TEST_CASE("a line break in a name does not take another line of its cell") {
    const Scene scene;
    test_support::writeFile(scene.files / "a\nb.tmp", "mine");

    const QTableWidget& table = analyze(scene, scene.files);

    REQUIRE(table.rowCount() == 1);
    CHECK(cell(table, 0, 1) == scene.files.string() + "/a?b.tmp");
    CHECK(cell(table, 0, 2) == "a?b.tmp");
}

TEST_CASE("most of the window is for the path") {
    Scene scene;
    scene.window.show();
    scene.window.showTab("top_files");

    const auto* table = scene.tab("top_files").findChild<QTableWidget*>();

    CHECK(table->columnWidth(1) > table->width() / 2);
}

TEST_CASE("with very many files it only shows the largest thousand") {
    const Scene scene;
    for (int i = 0; i < 1500; ++i)
        test_support::writeFile(scene.files / std::to_string(i), std::string(static_cast<size_t>(i), 'a'));

    const QTableWidget& table = analyze(scene, scene.files);

    REQUIRE(table.rowCount() == 1000);
    CHECK(cell(table, 0, 2) == "1499");
    CHECK(cell(table, 999, 2) == "500");
    CHECK(test_support::progress(scene.tab("top_files")) == "Largest files: 1,000 of 1,500");
}

TEST_CASE("a folder that cannot be opened is not an empty folder") {
    test_support::checkUnreadableFolders("top_files", "Analyze Top Files");
}

TEST_CASE("it can be cancelled, and used again") {
    const Scene scene;
    const auto slow = scene.folder.path() / "slow";
    test_support::createSlowFolder(slow);
    test_support::writeFile(scene.files / "one.bin", "mine");
    const QWidget& tab = scene.tab("top_files");
    test_support::writeFolder(tab, slow);
    button(tab, "Analyze Top Files")->click();

    button(tab, "Cancel")->click();
    test_support::waitForProgress(tab, "Cancelled");

    CHECK(tab.findChild<QTableWidget*>()->rowCount() == 0);
    CHECK(analyze(scene, scene.files).rowCount() == 1);
}

TEST_CASE("it can be used with the keyboard, with a screen reader and in Spanish") {
    const auto useIt = [](Scene& scene, QWidget& tab) {
        test_support::writeFile(scene.files / "one.bin", "mine");
        test_support::writeFolder(tab, scene.files);
        button(tab, "Analyze Top Files")->click();
        test_support::waitUntil([&] { return button(tab, "Analyze Top Files")->isEnabled(); });
    };
    const auto report = test_support::checkTab("top_files", useIt);

    CHECK(report.problems == "");
    CHECK(report.controls == 4);
}
