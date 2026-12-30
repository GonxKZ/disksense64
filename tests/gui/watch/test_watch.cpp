#include <doctest/doctest.h>

#include <algorithm>

#include <sys/resource.h>

#include <QTest>

#include "tests/gui/support/gui_support.h"

namespace fs = std::filesystem;
using test_support::Scene;

static bool says(const Scene& scene, const std::string& text) {
    return test_support::results(scene.tab("duplicates")).find(text) != std::string::npos;
}

static QCheckBox& watchBox(const Scene& scene) {
    return *test_support::checkBox(scene.tab("duplicates"), "Live monitor changes");
}

static bool isInIndex(const Scene& scene, const fs::path& file) {
    const std::vector<FileEntry> files = scene.services.lastResult.index().all();
    return std::any_of(files.begin(), files.end(),
                       [&file](const FileEntry& entry) { return entry.fullPath == file.string(); });
}

// The system tells of a new file some time after the box is checked, so this creates files until one is noticed. It
// gives that one.
static fs::path createUntilNoticed(const Scene& scene) {
    for (int i = 0; i < 60; ++i) {
        const fs::path file = scene.files / ("<b>new " + std::to_string(i));
        test_support::writeFile(file, "mine");
        if (QTest::qWaitFor([&] { return says(scene, "Added: " + file.string()); }, 1000))
            return file;
    }
    FAIL("nobody has noticed the new files");
    return {};
}

TEST_CASE("what appears and disappears in the folder is told, and written in the index") {
    Scene scene;
    test_support::writeFile(scene.files / "old", "mine");
    watchBox(scene).click();
    CHECK(test_support::results(scene.tab("duplicates")) == ""); // There is no folder to watch yet
    test_support::scanFolder(scene, scene.files);
    CHECK(says(scene, "Watching " + scene.files.string()));

    const fs::path added = createUntilNoticed(scene);
    test_support::waitUntil([&] { return isInIndex(scene, added); });
    fs::remove(added);
    fs::remove(scene.files / "old");

    test_support::waitUntil([&] { return says(scene, "Deleted: " + (scene.files / "old").string()); });
    test_support::waitUntil([&] { return !isInIndex(scene, added) && !isInIndex(scene, scene.files / "old"); });
}

TEST_CASE("the window closes while it watches a folder") {
    for (int i = 0; i < 5; ++i) {
        Scene scene;
        test_support::writeFile(scene.files / "sub" / "old", "mine");
        watchBox(scene).click();
        test_support::scanFolder(scene, scene.files);
        test_support::writeFile(scene.files / "new", "mine");
        QTest::qWait(i * 60);
    }
}

TEST_CASE("the watch goes after the last scan, and ends with its box") {
    Scene scene;
    test_support::writeFile(scene.files / "one" / "old", "mine");
    test_support::writeFile(scene.files / "two" / "old", "mine");
    watchBox(scene).click();
    test_support::scanFolder(scene, scene.files / "one");

    test_support::scanFolder(scene, scene.files / "two");
    CHECK(says(scene, "/one is no longer watched"));
    CHECK(says(scene, "Watching " + (scene.files / "two").string()));

    watchBox(scene).click();
    CHECK(says(scene, "/two is no longer watched"));
}

TEST_CASE("a scan that fails leaves the watch where it was") {
    Scene scene;
    test_support::writeFile(scene.files / "old", "mine");
    watchBox(scene).click();
    test_support::scanFolder(scene, scene.files);

    test_support::scanFolder(scene, scene.folder.path() / "missing");

    CHECK(says(scene, "could not be scanned"));
    CHECK_FALSE(says(scene, "is no longer watched"));
}

TEST_CASE("if the system does not let it watch, it says why and the box goes back") {
    Scene scene;
    test_support::writeFile(scene.files / "old", "mine");
    test_support::scanFolder(scene, scene.files);
    // A thread that starts without being able to open a file ends the program, and the scan has started some
    test_support::waitUntil([&] { return scene.services.tasks.children().isEmpty(); });

    // As when other programs have taken all that the system gives
    rlimit before = {};
    getrlimit(RLIMIT_NOFILE, &before);
    const rlimit none = {0, before.rlim_max};
    REQUIRE(setrlimit(RLIMIT_NOFILE, &none) == 0);
    watchBox(scene).click();
    setrlimit(RLIMIT_NOFILE, &before);

    CHECK_FALSE(watchBox(scene).isChecked());
    CHECK(says(scene, "The changes cannot be watched: Too many open files"));
}
