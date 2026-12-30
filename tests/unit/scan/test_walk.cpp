#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "tests/unit/scan/scan_support.h"

#ifndef _WIN32
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;
using State = ScanReport::State;
using test_support::ScannedFolder;
using test_support::scanFolder;
using test_support::TemporaryFolder;
using test_support::writeFile;
using Paths = std::vector<std::string>;

static Paths pathsOf(const ScannedFolder& scan) {
    Paths paths;
    for (const auto& [path, entry] : scan.files)
        paths.push_back(fs::path(path).generic_string());
    CHECK(scan.events == static_cast<int>(paths.size())); // each one, only once
    return paths;
}

TEST_CASE("it finds the files of every folder") {
    TemporaryFolder folder;
    writeFile(folder.path() / "one.txt", "1");
    writeFile(folder.path() / "a" / "two.txt", "2");
    writeFile(folder.path() / "a" / "b" / "three.txt", "3");
    fs::create_directory(folder.path() / "empty");

    const auto scan = scanFolder(folder.path());

    CHECK(pathsOf(scan) == Paths{"a/b/three.txt", "a/two.txt", "one.txt"});
    CHECK(scan.report.state == State::Completed);
}

TEST_CASE("leaving out a folder does not leave out the ones whose name begins the same") {
    TemporaryFolder folder;
    for (const char* name : {"docs", "docs.bak", "docs_important", "other/docs"})
        writeFile(folder.path() / name / "a.txt", "a");
    const Paths rest = {"docs.bak/a.txt", "docs_important/a.txt", "other/docs/a.txt"};

    const std::string docs = (folder.path() / "docs").string();
    const Paths waysToWriteIt = {docs, docs + "/", folder.path().string() + "/./other/..//docs"};
    for (const auto& excluded : waysToWriteIt) {
        CAPTURE(excluded);
        ScanOptions options;
        options.excludePaths = {excluded};
        CHECK(pathsOf(scanFolder(folder.path(), options)) == rest);
    }
}

TEST_CASE("a file can be left out too, and what is outside the folder makes no difference") {
    TemporaryFolder folder;
    writeFile(folder.path() / "photos" / "one.jpg", "1");
    writeFile(folder.path() / "photos" / "two.jpg", "2");
    ScanOptions options;
    options.excludePaths = {(folder.path() / "photos" / "one.jpg").string(), "/not/there", ""};
    CHECK(pathsOf(scanFolder(folder.path(), options)) == Paths{"photos/two.jpg"});

    // Somebody who asks for a folder wants to see it, although another scan leaves it out
    options.excludePaths = {folder.path().string(), (folder.path() / "photos").string()};
    CHECK(pathsOf(scanFolder(folder.path() / "photos", options)) == Paths{"one.jpg", "two.jpg"});
}

TEST_CASE("a relative folder can leave out a whole path, and the other way round") {
    TemporaryFolder folder;
    writeFile(folder.path() / "photos" / "one.jpg", "1");
    writeFile(folder.path() / "music" / "two.ogg", "2");
    const fs::path before = fs::current_path();
    fs::current_path(folder.path());

    ScanOptions options;
    options.excludePaths = {(folder.path() / "music").string()};
    const auto relativeFolder = scanFolder(".", options);
    options.excludePaths = {"music"};
    const auto relativeExclusion = scanFolder(folder.path(), options);

    fs::current_path(before);
    CHECK(pathsOf(relativeFolder) == Paths{"photos/one.jpg"});
    CHECK(pathsOf(relativeExclusion) == Paths{"photos/one.jpg"});
}

TEST_CASE("the extensions choose the files, not the folders") {
    TemporaryFolder folder;
    for (const char* name : {"README", "note.TXT", "photo.jpg", "sub.d/film.mkv", ".bashrc"})
        writeFile(folder.path() / name, "x");
    const auto chosen = [&](const Paths& included, const Paths& excluded) {
        ScanOptions options;
        options.includeExtensions = included;
        options.excludeExtensions = excluded;
        return pathsOf(scanFolder(folder.path(), options));
    };
    const Paths all = {".bashrc", "README", "note.TXT", "photo.jpg", "sub.d/film.mkv"};

    CHECK(chosen({}, {}) == all);
    CHECK(chosen({"*"}, {}) == all);
    CHECK(chosen({".txt"}, {}) == Paths{"note.TXT"});
    CHECK(chosen({"txt", ".MKV"}, {}) == Paths{"note.TXT", "sub.d/film.mkv"});
    CHECK(chosen({}, {".txt", "jpg"}) == Paths{".bashrc", "README", "sub.d/film.mkv"});
    CHECK(chosen({"*"}, {".txt"}) == Paths{".bashrc", "README", "photo.jpg", "sub.d/film.mkv"});
    CHECK(chosen({".txt"}, {".txt"}) == Paths{});
}

TEST_CASE("the sizes choose the files, and both limits are inside") {
    TemporaryFolder folder;
    for (const int size : {0, 9, 10, 20, 21})
        writeFile(folder.path() / std::to_string(size), std::string(size, 'x'));
    ScanOptions options;
    options.minFileSize = 10;
    CHECK(pathsOf(scanFolder(folder.path(), options)) == Paths{"10", "20", "21"});
    options.maxFileSize = 20;
    CHECK(pathsOf(scanFolder(folder.path(), options)) == Paths{"10", "20"});
    options.minFileSize = 0;
    CHECK(pathsOf(scanFolder(folder.path(), options)) == Paths{"0", "10", "20", "9"});
}

#ifndef _WIN32 // which does not have these links, names or files

TEST_CASE("it does not follow the links, wherever they lead") {
    TemporaryFolder folder;
    writeFile(folder.path() / "outside" / "private.txt", "do not touch");
    const fs::path chosen = folder.path() / "chosen";
    writeFile(chosen / "one.txt", "1");
    fs::create_directory(chosen / "sub");
    fs::create_directory_symlink(".", chosen / "loop");
    fs::create_directory_symlink("..", chosen / "sub" / "another loop");
    fs::create_directory_symlink(folder.path() / "outside", chosen / "sub" / "outside");
    fs::create_symlink("one.txt", chosen / "alias.txt");
    fs::create_symlink("itself", chosen / "itself");
    fs::create_symlink("nowhere", chosen / "broken");

    const auto scan = scanFolder(chosen);

    CHECK(pathsOf(scan) == Paths{"one.txt"});
    CHECK(scan.report.state == State::Completed);
    CHECK(scan.report.unread.empty());
}

TEST_CASE("the folder that somebody asks for can be a link") {
    TemporaryFolder folder;
    writeFile(folder.path() / "real" / "one.txt", "1");
    fs::create_directory_symlink("real", folder.path() / "link");

    CHECK(pathsOf(scanFolder(folder.path() / "link")) == Paths{"one.txt"});
}

TEST_CASE("following the links, it reads each folder once and says which files are links") {
    TemporaryFolder folder;
    writeFile(folder.path() / "outside" / "film.mkv", "film");
    const fs::path chosen = folder.path() / "chosen";
    writeFile(chosen / "one.txt", "1");
    fs::create_directory_symlink(".", chosen / "loop");
    fs::create_directory_symlink("..", chosen / "up");
    fs::create_symlink("one.txt", chosen / "alias.txt");
    fs::create_symlink("nowhere", chosen / "broken");
    ScanOptions options;
    options.followReparsePoints = true;

    const auto scan = scanFolder(chosen, options);

    CHECK(pathsOf(scan) == Paths{"alias.txt", "one.txt", "up/outside/film.mkv"});
    CHECK(scan.report.state == State::Completed);
    CHECK(scan.files.at("alias.txt").attributes.reparsePoint);
    CHECK_FALSE(scan.files.at("one.txt").attributes.reparsePoint);
    CHECK(scan.files.at("alias.txt").fileId == scan.files.at("one.txt").fileId);
}

TEST_CASE("following the links, one that leads to itself is something that it could not read") {
    TemporaryFolder folder;
    writeFile(folder.path() / "one.txt", "1");
    fs::create_symlink("itself", folder.path() / "itself");
    ScanOptions options;
    options.followReparsePoints = true;

    const auto scan = scanFolder(folder.path(), options);

    CHECK(pathsOf(scan) == Paths{"one.txt"});
    CHECK(scan.report.state == State::Incomplete);
    REQUIRE(scan.report.unread.size() == 1);
    CHECK(scan.report.unread[0].path == (folder.path() / "itself").string());
    CHECK(scan.report.unread[0].reason == std::errc::too_many_symbolic_link_levels);
}

TEST_CASE("any name that the system accepts is read") {
    TemporaryFolder folder;
    const Paths names = {"a\\b/inside.txt", "a/b/another.txt", "line\nbreak.txt", "not utf8 \xff\xfe.txt"};
    for (const auto& name : names)
        writeFile(folder.path() / name, name);

    const auto scan = scanFolder(folder.path());

    REQUIRE(scan.files.size() == names.size());
    for (const auto& name : names) {
        CAPTURE(name);
        REQUIRE(scan.files.contains(name));
        CHECK(scan.files.at(name).headTail16);
    }
}

// Writes a file under many folders, one inside another. It goes down into each of them, because the system does not
// accept the whole path at once. Returns false if it does not accept the folders in any way.
static bool writeDeepFile(const fs::path& root, const std::string& name, int levels) {
    const fs::path before = fs::current_path();
    fs::current_path(root);
    std::error_code error;
    for (int i = 0; i < levels && !error; ++i) {
        if (fs::create_directory(name, error))
            fs::current_path(name, error);
    }
    if (!error)
        writeFile("./treasure.txt", "gold");
    fs::current_path(before);
    return !error;
}

TEST_CASE("it reaches a folder that is 1500 levels deep") {
    TemporaryFolder folder;
    REQUIRE(writeDeepFile(folder.path(), "d", 1500));

    const auto scan = scanFolder(folder.path());

    REQUIRE(scan.files.size() == 1);
    CHECK(scan.files.begin()->first.size() == 1500 * 2 + std::string("treasure.txt").size());
    CHECK(scan.report.state == State::Completed);
}

TEST_CASE("a path can be longer than what the system accepts at once") {
    for (const int levels : {35, 60}) { // almost two and three times the 4096 letters that it accepts
        TemporaryFolder folder;
        if (!writeDeepFile(folder.path(), std::string(200, 'n'), levels)) {
            // AppArmor, which guards the containers of Docker, does not accept more than 8192 letters in any way
            REQUIRE(levels == 60);
            MESSAGE("not tried with ", levels, " levels");
            continue;
        }

        const auto scan = scanFolder(folder.path());

        CAPTURE(levels);
        REQUIRE(scan.files.size() == 1);
        const auto& [path, entry] = *scan.files.begin();
        CHECK(path.substr(levels * size_t{201}) == "treasure.txt");
        CHECK(entry.sizeLogical == 4);
        CHECK(entry.headTail16);
        CHECK(scan.report.unread.empty());
    }
}

TEST_CASE("it does not wait for somebody to write in a pipe") {
    TemporaryFolder folder;
    REQUIRE(mkfifo((folder.path() / "pipe").c_str(), 0600) == 0);
    writeFile(folder.path() / "file", "x");

    alarm(20); // nobody will, so waiting for it would never end
    const auto scan = scanFolder(folder.path());
    alarm(0);

    CHECK(pathsOf(scan) == Paths{"file"});
    CHECK(scan.report.state == State::Completed);
}

TEST_CASE("it does not enter /proc or /sys, not even when it can go to other disks") {
    // Of the root folder, only what matters here
    ScanOptions options;
    options.computeHeadTail = false;
    options.crossFileSystems = true;
    for (const auto& entry : fs::directory_iterator("/")) {
        if (entry.path() != "/proc" && entry.path() != "/sys")
            options.excludePaths.push_back(entry.path().string());
    }

    ScanReport report = Scanner().scanVolume("/", options, [](const ScanEvent&) {});

    std::sort(report.notEntered.begin(), report.notEntered.end());
    CHECK(report.notEntered == Paths{"/proc", "/sys"});
    CHECK(report.files == 0);
    CHECK(report.state == State::Completed);
}

TEST_CASE("asking for /proc is a mistake, and not an empty folder") {
    for (const char* folder : {"/proc", "/proc/self", "/sys"}) {
        CAPTURE(folder);
        const ScanReport report = Scanner().scanVolume(folder, {}, [](const ScanEvent&) {});
        CHECK(report.state == State::Incomplete);
        CHECK(report.files == 0);
        REQUIRE(report.unread.size() == 1);
        CHECK(report.unread[0].path == folder);
        CHECK(report.unread[0].reason == std::errc::not_supported);
    }
}

#endif
