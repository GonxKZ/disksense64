// What can be asked to the index

#include <doctest/doctest.h>

#include <atomic>
#include <limits>
#include <thread>
#include <utility>

#include "tests/support/test_support.h"
#include "tests/unit/index/index_support.h"

using namespace test_support;

static FileEntry modifiedAt(const std::string& path, uint64_t date, uint64_t size = 1) {
    FileEntry entry = fileEntry(path, size);
    entry.timestamps.lastWriteTime = date;
    return entry;
}

TEST_CASE("the files of a folder are read one by one, until the caller has enough") {
    TemporaryFolder folder;
    FileIndex index(folder.path());
    for (int i = 0; i < 1000; ++i)
        index.put(fileEntry("/a/" + std::to_string(1000 + i)));
    index.put(fileEntry("/b/1"));

    CHECK(findPaths(index, {.folder = "/a"}).size() == 1000);
    CHECK(findPaths(index, {.folder = "/a", .descending = true}).front() == "/a/1999");
    CHECK(findPaths(index, {.folder = "/c"}).empty());

    int visited = 0;
    CHECK(index.find({.folder = "/a"}, [&](const FileEntry&) { return ++visited < 300; }).reason == "");
    CHECK(visited == 300);
}

TEST_CASE("the largest files of a folder") {
    TemporaryFolder folder;
    FileIndex index(folder.path());
    const uint64_t largest = std::numeric_limits<int64_t>::max();
    index.put(fileEntry("/a/sub/large", 3000));
    index.put(fileEntry("/a/b", 200));
    index.put(fileEntry("/a/a", 200));
    index.put(fileEntry("/a/huge", largest));
    index.put(fileEntry("/a/empty", 0));
    index.put(fileEntry("/b/other", 9999));

    const FileQuery three = {.folder = "/a", .order = FileOrder::Size, .descending = true, .limit = 3};
    CHECK(findPaths(index, three) == Paths{"/a/huge", "/a/sub/large", "/a/a"});
    CHECK(findPaths(index, {.order = FileOrder::Size, .limit = 2}) == Paths{"/a/empty", "/a/a"});
    CHECK(findPaths(index, {.limit = 0}).empty());
}

TEST_CASE("files by part of their name, type, size and date, in the order that is asked") {
    TemporaryFolder folder;
    FileIndex index(folder.path());
    index.put(modifiedAt("/a/Informe de AÑO.pdf", 300, 50));
    index.put(modifiedAt("/a/informe/readme.txt", 200, 10)); // Only its folder has the text
    index.put(modifiedAt("/a/sub/INFORME.PDF", 100, 70));
    index.put(modifiedAt("/a/informe.pdf.zip", 400, 60));
    index.put(modifiedAt("/b/informe.pdf", 500, 80));

    CHECK(findPaths(index, {.folder = "/a", .name = "informe"}) ==
          Paths{"/a/Informe de AÑO.pdf", "/a/informe.pdf.zip", "/a/sub/INFORME.PDF"});
    CHECK(findPaths(index, {.name = "de ano"}) == Paths{"/a/Informe de AÑO.pdf"});
    CHECK(findPaths(index, {.folder = "/a", .extensions = {"pdf"}, .order = FileOrder::Size}) ==
          Paths{"/a/Informe de AÑO.pdf", "/a/sub/INFORME.PDF"});
    CHECK(findPaths(index, {.extensions = {"txt", "zip"}, .order = FileOrder::Modified, .descending = true}) ==
          Paths{"/a/informe.pdf.zip", "/a/informe/readme.txt"});

    // Both ends count
    CHECK(findPaths(index, {.minSize = 60, .maxSize = 70}).size() == 2);
    CHECK(findPaths(index, {.minSize = 71, .maxSize = 79}).empty());
    CHECK(findPaths(index, {.minSize = 60, .maxSize = std::numeric_limits<uint64_t>::max()}).size() == 3);
    CHECK(findPaths(index, {.modifiedFrom = 200, .modifiedTo = 400}).size() == 3);
    CHECK(findPaths(index, {.modifiedTo = 100}) == Paths{"/a/sub/INFORME.PDF"});

    CHECK(findPaths(index, {.folder = "/a",
                            .name = "informe",
                            .extensions = {"pdf", "zip"},
                            .minSize = 55,
                            .modifiedFrom = 100,
                            .modifiedTo = 400,
                            .order = FileOrder::Modified,
                            .descending = true,
                            .limit = 1}) == Paths{"/a/informe.pdf.zip"});
}

TEST_CASE("the text of a search is not an order for the database") {
    TemporaryFolder folder;
    FileIndex index(folder.path());
    index.put(fileEntry("/a/100%.txt"));
    index.put(fileEntry("/a/100x.txt"));
    index.put(fileEntry("/a/it's.txt"));
    index.put(fileEntry("/a/caf\xE9.txt"));

    CHECK(findPaths(index, {.name = "100%"}) == Paths{"/a/100%.txt"});
    CHECK(findPaths(index, {.name = "_"}).empty());
    CHECK(findPaths(index, {.name = "t's"}) == Paths{"/a/it's.txt"});
    CHECK(findPaths(index, {.name = "\xE9"}) == Paths{"/a/caf\xE9.txt"});
    CHECK(findPaths(index, {.name = "') OR TRUE --"}).empty());
    CHECK(findPaths(index, {.folder = "/a' OR '1' = '1"}).empty());
    CHECK(findPaths(index, {.extensions = {"txt') --"}}).empty());
}

TEST_CASE("files whose size is repeated inside the folder") {
    TemporaryFolder folder;
    FileIndex index(folder.path());
    index.put(fileEntry("/a/1", 100));
    index.put(fileEntry("/a/sub/2", 100));
    index.put(fileEntry("/a/3", 200)); // The other one is out of the folder
    index.put(fileEntry("/b/4", 200));
    index.put(fileEntry("/a/5", 0));
    index.put(fileEntry("/a/6", 0));
    index.put(fileEntry("/a/7", 300));
    index.put(fileEntry("/a/8", 300));
    index.put(fileEntry("/a/9", 300));

    FileQuery query = {.folder = "/a", .minSize = 1, .repeatedSize = true, .order = FileOrder::Size};
    CHECK(findPaths(index, query) == Paths{"/a/1", "/a/sub/2", "/a/7", "/a/8", "/a/9"});
    query.descending = true;
    CHECK(findPaths(index, query) == Paths{"/a/7", "/a/8", "/a/9", "/a/1", "/a/sub/2"});
    CHECK(findPaths(index, {.repeatedSize = true}).size() == 9);
}

TEST_CASE("a path leaves the index alone or with all that is inside it") {
    TemporaryFolder folder;
    FileIndex index(folder.path());
    for (const char* path : {"/a", "/a/1", "/a/sub/2", "/a/subject", "/ab", "/b/3"})
        index.put(fileEntry(path));

    CHECK(index.removePath("/a").reason == "");
    CHECK(findPaths(index) == Paths{"/a/1", "/a/sub/2", "/a/subject", "/ab", "/b/3"});
    CHECK(index.removeTree("/a/sub").reason == "");
    CHECK(findPaths(index) == Paths{"/a/1", "/a/subject", "/ab", "/b/3"});
    CHECK(index.removeTree("/a/1").reason == "");
    CHECK(index.removeTree("/a/").reason == "");
    CHECK(findPaths(index) == Paths{"/ab", "/b/3"});
    CHECK(index.removeTree("/").reason == "");
    CHECK(findPaths(FileIndex(folder.path())).size() == 2); // Not saved yet
    CHECK(findPaths(index).empty());
}

TEST_CASE("changes are applied in the order in which they arrive") {
    TemporaryFolder folder;
    FileIndex index(folder.path());
    index.put(fileEntry("/a/1", 1));
    index.removeTree("/a");
    index.put(fileEntry("/a/1", 2));
    index.put(fileEntry("/a/2"));
    index.removePath("/a/2");
    const auto entries = find(index);
    REQUIRE(entries.size() == 1);
    CHECK(entries[0].sizeLogical == 2);
}

TEST_CASE("a visitor can use the index") {
    TemporaryFolder folder;
    FileIndex index(folder.path());
    for (int i = 0; i < 600; ++i)
        index.put(fileEntry("/a/" + std::to_string(i)));

    size_t visited = 0;
    const auto removeIt = [&](const FileEntry& entry) {
        CHECK(index.removePath(entry.fullPath).reason == "");
        if (++visited % 100 == 0)
            CHECK(findPaths(index).size() == 600 - visited);
        return true;
    };
    CHECK(index.find({}, removeIt).reason == "");
    CHECK(visited == 600);
    CHECK(findPaths(index).empty());
}

TEST_CASE("what stops meeting the conditions while it is read is not given") {
    TemporaryFolder folder;
    FileIndex index(folder.path());
    for (int i = 0; i < 1000; ++i)
        index.put(fileEntry("/a/" + std::to_string(1000 + i), 10));

    bool isFirst = true;
    size_t visited = 0;
    const auto visit = [&](const FileEntry& entry) {
        if (std::exchange(isFirst, false)) {
            index.removePath("/a/1999");
            index.put(fileEntry("/b/new", 10)); // Without checking again, it would come in place of the removed one
            index.put(fileEntry("/a/1998", 5));
            index.flush();
        }
        CHECK(entry.fullPath != "/b/new");
        CHECK(entry.sizeLogical == 10);
        ++visited;
        return true;
    };
    CHECK(index.find({.folder = "/a", .minSize = 10}, visit).reason == "");
    CHECK(visited == 998);
}

TEST_CASE("one thread asks everything while another one scans") {
    TemporaryFolder folder;
    FileIndex index(folder.path());
    index.put(fileEntry("/a/0.txt", 7));
    std::atomic<bool> isDone = false;

    std::thread scan([&] {
        for (int round = 0; round < 3; ++round) {
            index.beginScan("/a");
            for (int i = 0; i < 2000; ++i)
                index.put(fileEntry("/a/" + std::to_string(i) + ".txt", i % 7));
            index.removePath("/a/1999.txt");
            index.removeTree("/a/1998.txt");
            index.finishScan();
        }
        isDone = true;
    });
    size_t seen = 0;
    do {
        const size_t now = findPaths(index, {.folder = "/a"}).size();
        CHECK(now + 2 >= seen); // The two that are removed in each round
        seen = now;
        findPaths(index, {.name = "19", .extensions = {"txt"}, .minSize = 1, .order = FileOrder::Modified});
        findPaths(index, {.repeatedSize = true, .order = FileOrder::Size, .descending = true, .limit = 50});
        findScans(index);
        index.flush();
    } while (!isDone);
    scan.join();

    CHECK(findPaths(index).size() == 1998);
    CHECK(findScans(index, "/a").size() == 3);
}
