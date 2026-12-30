// The scans that the index remembers, and what they remove from it

#include <doctest/doctest.h>

#include <limits>

#include "tests/support/test_support.h"
#include "tests/unit/index/index_support.h"

using namespace test_support;

// A whole scan that finds these files, with 10 bytes in each one
static void scan(FileIndex& index, const std::string& folder, const Paths& files, const ScanOutcome& outcome = {}) {
    CHECK(index.beginScan(folder).reason == "");
    for (const auto& file : files)
        CHECK(index.put(fileEntry(file, 10)).reason == "");
    CHECK(index.finishScan(outcome).reason == "");
}

TEST_CASE("a scan removes the files of its folder that are gone, and no others") {
    TemporaryFolder folder;
    FileIndex index(folder.path());
    scan(index, "/a", {"/a/1", "/a/2", "/a/sub/3"});
    // Names that start like the folder, just before and just after what is inside it
    scan(index, "/", {"/a/1", "/a/2", "/a/sub/3", "/a", "/a-b/4", "/a.txt", "/a0", "/ab/5", "/b/6"});

    scan(index, "/a", {"/a/2", "/a/new"});

    CHECK(findPaths(index) == Paths{"/a", "/a-b/4", "/a.txt", "/a/2", "/a/new", "/a0", "/ab/5", "/b/6"});
    CHECK(findPaths(FileIndex(folder.path())).size() == 8);
}

TEST_CASE("a cancelled scan does not remove anything") {
    TemporaryFolder folder;
    FileIndex index(folder.path());
    scan(index, "/a", {"/a/1", "/a/2", "/a/3"});

    scan(index, "/a", {"/a/2", "/a/new"}, {.cancelled = true});

    CHECK(findPaths(index) == Paths{"/a/1", "/a/2", "/a/3", "/a/new"});
}

TEST_CASE("a scan does not remove what it could not check") {
    TemporaryFolder folder;
    const Paths before = {"/a/1", "/a/locked/2", "/a/locked/sub/3", "/a/locked-not/4", "/a/file", "/a/filed"};
    {
        FileIndex index(folder.path());
        scan(index, "/a", before);
        scan(index, "/a", {}, {.unread = {"/a/locked", "/a/file"}});
        CHECK(findPaths(index) == Paths{"/a/file", "/a/locked/2", "/a/locked/sub/3"});
    }

    // If all that is known is that something is missing, the whole folder counts as unread
    FileIndex index(folder.path());
    scan(index, "/a", {"/a/new"}, {.unread = {"/a/"}});
    CHECK(findPaths(index) == Paths{"/a/file", "/a/locked/2", "/a/locked/sub/3", "/a/new"});

    // The next scan that can read them removes them
    scan(index, "/a", {"/a/new"});
    CHECK(findPaths(index) == Paths{"/a/new"});
}

TEST_CASE("the scans of a folder are saved with their date, totals and result") {
    TemporaryFolder folder;
    const auto before = std::chrono::system_clock::now() - std::chrono::seconds(1);
    {
        FileIndex index(folder.path());
        scan(index, "/a", {"/a/1", "/a/sub/2"});
        scan(index, "/b/", {"/b/1"}, {.unread = {"/b/locked"}});
        scan(index, "/a", {"/a/1"}, {.cancelled = true});
        scan(index, "/a", {"/a/1", "/a/2", "/a/3"});
        CHECK(index.beginScan("/a").reason == "");
        CHECK(index.put(fileEntry("/a/4", 10)).reason == "");
    }

    const FileIndex index(folder.path());
    const auto scans = findScans(index, "/a/");
    REQUIRE(scans.size() == 4);
    CHECK(scans[0].state == ScanState::Completed);
    CHECK(scans[0].files == 2);
    CHECK(scans[0].bytes == 20);
    CHECK(scans[1].state == ScanState::Cancelled);
    CHECK(scans[1].files == 1);
    CHECK(scans[2].state == ScanState::Completed);
    CHECK(scans[2].files == 3);
    CHECK(scans[2].bytes == 30);
    CHECK(scans[3].state == ScanState::Unfinished);
    CHECK(scans[3].files == 0);
    for (const auto& scan : scans) {
        CHECK(scan.folder == "/a");
        CHECK(scan.started >= before);
        CHECK(scan.started <= std::chrono::system_clock::now());
    }

    const auto all = findScans(index);
    REQUIRE(all.size() == 5);
    CHECK(all[1].folder == "/b");
    CHECK(all[1].state == ScanState::Incomplete);
    CHECK(all[1].files == 1);
    CHECK(findScans(index, "/c").empty());
}

TEST_CASE("the root is a folder like any other") {
    TemporaryFolder folder;
    FileIndex index(folder.path());
    scan(index, "/", {"/a", "/b/c"});
    scan(index, "/", {"/b/c"});
    CHECK(findPaths(index) == Paths{"/b/c"});
    CHECK(findScans(index, "/").size() == 2);
}

TEST_CASE("files that were put without a scan are removed by the next one if they are gone") {
    TemporaryFolder folder;
    FileIndex index(folder.path());
    index.put(fileEntry("/a/1"));
    index.put(fileEntry("/a/2"));
    index.put(fileEntry("/b/3"));
    index.flush();
    scan(index, "/a", {"/a/2"});
    index.put(fileEntry("/a/4"));
    CHECK(findPaths(index) == Paths{"/a/2", "/a/4", "/b/3"});
    scan(index, "/a", {"/a/2"});
    CHECK(findPaths(index) == Paths{"/a/2", "/b/3"});
}

TEST_CASE("two programs can scan at the same time without removing the files of each other") {
    TemporaryFolder folder;
    FileIndex console(folder.path());
    FileIndex window(folder.path());
    const auto put = [](FileIndex& index, const std::string& path) {
        index.put(fileEntry(path));
        CHECK(index.flush().reason == "");
    };
    put(console, "/a/gone");
    put(console, "/a/sub/gone");

    CHECK(console.beginScan("/a").reason == "");
    put(console, "/a/1");
    CHECK(window.beginScan("/a/sub").reason == "");
    put(window, "/a/sub/2");
    put(console, "/a/sub/3");
    CHECK(window.finishScan().reason == "");
    CHECK(findPaths(console) == Paths{"/a/1", "/a/gone", "/a/sub/2", "/a/sub/3"});
    put(console, "/a/4");
    CHECK(console.finishScan().reason == "");

    CHECK(findPaths(window) == Paths{"/a/1", "/a/4", "/a/sub/2", "/a/sub/3"});
    CHECK(findScans(window, "/a").at(0).files == 4); // All that is in the folder, whoever has saved it
}

TEST_CASE("the size of a scan can go beyond what SQLite adds up") {
    // Two sparse files of the largest size of Linux. It takes a moment to create them: truncate -s 8E
    TemporaryFolder folder;
    FileIndex index(folder.path());
    const uint64_t largest = std::numeric_limits<int64_t>::max();
    index.beginScan("/a");
    index.put(fileEntry("/a/1", largest));
    index.put(fileEntry("/a/2", largest));
    CHECK(index.finishScan().reason == "");
    CHECK(findScans(index).at(0).bytes == 2 * largest);
}

TEST_CASE("a scan that begins before the last one has ended takes its place") {
    TemporaryFolder folder;
    FileIndex index(folder.path());
    scan(index, "/a", {"/a/1", "/a/2"});
    CHECK(index.beginScan("/a").reason == "");
    index.put(fileEntry("/a/1", 10));
    scan(index, "/b", {"/b/3"});

    CHECK(findPaths(index) == Paths{"/a/1", "/a/2", "/b/3"});
    const auto scans = findScans(index);
    REQUIRE(scans.size() == 3);
    CHECK(scans[1].folder == "/a");
    CHECK(scans[1].state == ScanState::Unfinished);
    CHECK(scans[2].state == ScanState::Completed);
    CHECK(index.finishScan().reason == "No scan has begun");
}

TEST_CASE("a scan that has not begun cannot end") {
    TemporaryFolder folder;
    FileIndex index(folder.path());
    index.put(fileEntry("/a/1"));
    CHECK(index.finishScan().reason == "No scan has begun");
    scan(index, "/a", {"/a/1"});
    CHECK(index.finishScan().reason == "No scan has begun");
    CHECK(findPaths(index) == Paths{"/a/1"});
}
