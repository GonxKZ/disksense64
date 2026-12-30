// The methods that the programs have used since the index was only in memory

#include <doctest/doctest.h>

#include <string>
#include <thread>
#include <vector>

#include "core/index/lsm_index.h"
#include "tests/support/test_support.h"

static FileEntry file(const std::string& path, FileId id, uint64_t size) {
    FileEntry entry(1, id, 0, size);
    entry.fullPath = path;
    return entry;
}

static std::vector<std::string> paths(const std::vector<FileEntry>& entries) {
    std::vector<std::string> result;
    for (const auto& entry : entries)
        result.push_back(entry.fullPath);
    return result;
}

using Paths = std::vector<std::string>;

TEST_CASE("scanning the same folder again keeps one entry per file, with its last data") {
    test_support::TemporaryFolder folder;
    LSMIndex index(folder.path());
    index.put(file("/a/notes.txt", 10, 100));
    index.put(file("/a/photo.jpg", 11, 200));

    // Many editors save to a new file and rename it: same path, different number
    index.put(file("/a/notes.txt", 12, 150));

    CHECK(paths(index.all()) == Paths{"/a/notes.txt", "/a/photo.jpg"});
    CHECK_FALSE(index.get(1, 10).has_value());
    CHECK(index.get(1, 12).value_or(FileEntry{}).sizeLogical == 150);
}

TEST_CASE("files can be found by their size") {
    test_support::TemporaryFolder folder;
    LSMIndex index(folder.path());
    index.put(file("/a/one", 1, 4096));
    index.put(file("/b/two", 2, 4096));
    index.put(file("/b/three", 3, 5000));

    CHECK(paths(index.getBySize(4096)) == Paths{"/a/one", "/b/two"});
    CHECK(index.getBySize(1).empty());
}

TEST_CASE("a file leaves the index by its path or by its number") {
    test_support::TemporaryFolder folder;
    LSMIndex index(folder.path());
    index.put(file("/a/one", 1, 10));
    index.put(file("/a/two", 2, 20));
    index.put(file("/a/three", 3, 30));

    index.removePath("/a/one");
    index.remove(1, 2);
    index.remove(1, 99);
    index.removePath("/not/there");

    CHECK(paths(index.all()) == Paths{"/a/three"});
}

TEST_CASE("it can be read while another thread scans") {
    test_support::TemporaryFolder folder;
    LSMIndex index(folder.path());
    const uint64_t big = 1024 * 1024 * 1024;

    std::thread scan([&] {
        for (int i = 0; i < 2000; ++i)
            index.put(file("/a/" + std::to_string(i), i, big));
    });
    size_t seen = 0;
    while (seen < 2000) {
        const size_t now = index.all().size();
        CHECK(now >= seen);
        seen = now;
    }
    scan.join();

    CHECK(index.getBySize(big).size() == 2000);
}
