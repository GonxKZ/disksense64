#include <doctest/doctest.h>

#include <csignal>
#include <thread>

#include <sys/resource.h>

#include <QJsonArray>
#include <QJsonDocument>
#include <QMessageBox>
#include <QStatusBar>

#include "dialogs/export/export_file.h"
#include "tests/gui/support/gui_support.h"

namespace fs = std::filesystem;
using test_support::Scene;

// Exports with the menu and waits until the window says that it has ended
static void exportTo(const Scene& scene, const fs::path& file) {
    test_support::answerFileDialog(file);
    test_support::menuEntry(scene.window, "Export Results...")->trigger();
    test_support::waitUntil(
        [&] { return scene.window.statusBar()->currentMessage().contains(test_support::toQString(file)); });
}

static QJsonArray readJson(const fs::path& file) {
    return QJsonDocument::fromJson(QByteArray::fromStdString(test_support::readFile(file))).array();
}

TEST_CASE("two folders scanned one after the other are both exported") {
    Scene scene;
    for (int i = 0; i < 40; ++i)
        test_support::writeFile(scene.files / "first" / (std::to_string(i) + ".txt"), std::string(200 + i, 'a'));
    for (int i = 0; i < 3; ++i)
        test_support::writeFile(scene.files / "second" / (std::to_string(i) + ".txt"), std::string(5000, 'b'));
    test_support::scanFolder(scene, scene.files / "first");
    test_support::scanFolder(scene, scene.files / "second");
    const fs::path file = scene.folder.path() / "files.json";

    exportTo(scene, file);

    CHECK(readJson(file).size() == 43);
    CHECK(scene.window.statusBar()->currentMessage().toStdString() == "Files written in " + file.string() + ": 43");
}

TEST_CASE("the name of a file cannot add another one to what is exported") {
    Scene scene;
    test_support::writeFile(scene.files / R"(a","size":0},{"path":"b)", "mine");
    test_support::scanFolder(scene, scene.files);

    exportTo(scene, scene.folder.path() / "list.JSON");
    exportTo(scene, scene.folder.path() / "list.csv");

    const QJsonArray entries = readJson(scene.folder.path() / "list.JSON");
    REQUIRE(entries.size() == 1);
    CHECK(entries[0]["path"].toString().toStdString() == scene.files.string() + R"(/a","size":0},{"path":"b)");
    CHECK(entries[0]["size"].toInt() == 4);
    CHECK(test_support::readFile(scene.folder.path() / "list.csv") ==
          "path,size\n\"" + scene.files.string() + R"(/a"",""size"":0},{""path"":""b",4)" + "\n");
}

TEST_CASE("without any file the export is empty, but it is valid") {
    const Scene scene;

    exportTo(scene, scene.folder.path() / "files.json");

    const std::string text = test_support::readFile(scene.folder.path() / "files.json");
    CHECK(QJsonDocument::fromJson(QByteArray::fromStdString(text)).isArray());
    CHECK(readJson(scene.folder.path() / "files.json").isEmpty());
}

namespace {

// While it lasts, no file can be larger than this. It is what a program sees when the disk is full.
class FullDisk {
public:
    explicit FullDisk(rlim_t bytes) {
        std::signal(SIGXFSZ, SIG_IGN);
        getrlimit(RLIMIT_FSIZE, &m_before);
        const rlimit limit = {bytes, m_before.rlim_max};
        REQUIRE(setrlimit(RLIMIT_FSIZE, &limit) == 0);
    }
    ~FullDisk() { setrlimit(RLIMIT_FSIZE, &m_before); }
    FullDisk(const FullDisk&) = delete;
    FullDisk& operator=(const FullDisk&) = delete;

private:
    rlimit m_before = {};
};

} // namespace

TEST_CASE("when the disk is full it says so, and the file that was there stays whole") {
    Scene scene;
    for (int i = 0; i < 2000; ++i)
        test_support::writeFile(scene.files / std::to_string(i), "mine");
    test_support::scanFolder(scene, scene.files);
    const fs::path file = scene.folder.path() / "files.json";
    test_support::writeFile(file, "the one of yesterday");

    {
        const FullDisk full(16 * 1024);
        test_support::answerFileDialog(file);
        test_support::menuEntry(scene.window, "Export Results...")->trigger();
        test_support::waitUntil([&] { return scene.window.findChild<QMessageBox*>() != nullptr; });
    }

    CHECK(scene.window.findChild<QMessageBox*>()->text().toStdString() ==
          doctest::Contains("The results could not be exported: "));
    CHECK(test_support::readFile(file) == "the one of yesterday");
}

TEST_CASE("a cancelled export leaves the file that was there") {
    const test_support::TemporaryFolder folder;
    const fs::path file = folder.path() / "files.csv";
    test_support::writeFile(file, "the one of yesterday");
    BackgroundTasks tasks;
    QObject owner;

    Task* task = tasks.run(
        &owner,
        [name = test_support::toQString(file)](TaskControl& control) {
            while (!control.cancelled())
                std::this_thread::yield();
            exportFiles(std::vector<FileEntry>(10), name, control);
            return true;
        },
        [](bool) {});
    bool hasEnded = false;
    QObject::connect(task, &Task::ended, &owner, [&] { hasEnded = true; });
    task->cancel();
    test_support::waitUntil([&] { return hasEnded; });

    CHECK(test_support::readFile(file) == "the one of yesterday");
}
