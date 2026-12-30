// What the index keeps from one run to the next

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <utility>

#include "tests/support/test_support.h"
#include "tests/unit/index/index_support.h"

namespace fs = std::filesystem;
using namespace test_support;

TEST_CASE("the next run reads what the last one saved, field by field") {
    TemporaryFolder folder;
    FileEntry photo = fileEntry("/home/ana/fotos/niña.jpg", 123456789012, 77);
    photo.volumeId = 0xFFFFFFFFFFFFFFFF;
    photo.sizeOnDisk = 4096;
    photo.attributes.hidden = true;
    photo.attributes.virtualFile = true;
    photo.timestamps.creationTime = 133000000000000001;
    photo.timestamps.lastWriteTime = 133000000000000002;
    photo.timestamps.lastAccessTime = 133000000000000003;
    photo.timestamps.changeTime = 133000000000000004;
    photo.headTail16 = std::vector<uint8_t>{0, 1, 2, 255};
    photo.contentHash = std::vector<uint8_t>(32, 7);
    {
        FileIndex index(folder.path());
        CHECK(index.put(photo).reason == "");
        CHECK(index.put(fileEntry("/home/ana/vacío", 0)).reason == "");
        CHECK(index.flush().reason == "");
    }

    const FileIndex index(folder.path());
    const auto entries = find(index);

    REQUIRE(entries.size() == 2);
    CHECK(entries[0].fullPath == photo.fullPath);
    CHECK(entries[0].volumeId == photo.volumeId);
    CHECK(entries[0].fileId == photo.fileId);
    CHECK(entries[0].sizeLogical == photo.sizeLogical);
    CHECK(entries[0].sizeOnDisk == photo.sizeOnDisk);
    CHECK(entries[0].attributes.hidden);
    CHECK(entries[0].attributes.virtualFile);
    CHECK_FALSE(entries[0].attributes.readOnly);
    CHECK_FALSE(entries[0].attributes.system);
    CHECK(entries[0].timestamps.creationTime == photo.timestamps.creationTime);
    CHECK(entries[0].timestamps.lastWriteTime == photo.timestamps.lastWriteTime);
    CHECK(entries[0].timestamps.lastAccessTime == photo.timestamps.lastAccessTime);
    CHECK(entries[0].timestamps.changeTime == photo.timestamps.changeTime);
    CHECK(entries[0].headTail16 == photo.headTail16);
    CHECK(entries[0].contentHash == photo.contentHash);
    CHECK_FALSE(entries[1].headTail16.has_value());
    CHECK_FALSE(entries[1].contentHash.has_value());
}

// The cases L1 to L8 of the audit: what the first index did wrong

TEST_CASE("large files do not block it") {
    TemporaryFolder folder;
    FileIndex index(folder.path());
    for (int i = 0; i < 3; ++i)
        CHECK(index.put(fileEntry("/v/" + std::to_string(i) + ".mkv", 40ull << 30)).reason == "");
    CHECK(findPaths(index).size() == 3);
}

TEST_CASE("scanning five documents twice keeps five entries") {
    TemporaryFolder folder;
    FileIndex index(folder.path());
    for (int scan = 0; scan < 2; ++scan) {
        for (int i = 0; i < 5; ++i)
            index.put(fileEntry("/docs/" + std::to_string(i) + ".odt", 20000 + i, i));
        CHECK(index.flush().reason == "");
        CHECK(findPaths(index).size() == 5);
    }
}

TEST_CASE("scanning a second folder keeps the first one") {
    TemporaryFolder folder;
    for (const auto& [name, count] : {std::pair("/a/", 50), std::pair("/b/", 7)}) {
        FileIndex index(folder.path());
        for (int i = 0; i < count; ++i)
            index.put(fileEntry(name + std::to_string(i)));
    }

    const FileIndex index(folder.path());
    CHECK(findPaths(index).size() == 57);
    CHECK(findPaths(index, {.folder = "/a"}).size() == 50);
}

TEST_CASE("what is removed does not come back, whether it was saved or not") {
    TemporaryFolder folder;
    for (const bool isSaved : {false, true}) {
        CAPTURE(isSaved);
        FileIndex index(folder.path());
        index.put(fileEntry("/v/borrado.txt", 10, 7));
        if (isSaved)
            index.flush();
        index.removePath("/v/borrado.txt");
        CHECK(findPaths(index).empty());
        CHECK(index.flush().reason == "");
        CHECK(findPaths(index).empty());
        CHECK(findPaths(FileIndex(folder.path())).empty());
    }
}

TEST_CASE("closing it saves what was waiting and does not take ten seconds") {
    TemporaryFolder folder;
    const auto start = std::chrono::steady_clock::now();
    {
        FileIndex(folder.path()).put(fileEntry("/a"));
    }
    CHECK(std::chrono::steady_clock::now() - start < std::chrono::seconds(5));
    CHECK(findPaths(FileIndex(folder.path())) == Paths{"/a"});
}

TEST_CASE("two files whose number only differs above bit 32 are two entries") {
    // It happens in large XFS disks. The scanner kept 32 bits and one of the two was lost.
    TemporaryFolder folder;
    {
        FileIndex index(folder.path());
        index.put(fileEntry("/disk/enero.txt", 16, 0x100000080));
        index.put(fileEntry("/disk/junio.txt", 16, 0x200000080));
    }
    const auto entries = find(FileIndex(folder.path()));
    REQUIRE(entries.size() == 2);
    CHECK(entries[0].fileId == 0x100000080);
    CHECK(entries[1].fileId == 0x200000080);
}

TEST_CASE("a name comes back byte by byte") {
    const Paths names = {
        "/a/caf\xE9.txt",                  // Latin-1, which is not valid UTF-8
        "/a/\xFF\xFE\x80",                 // Not text in any encoding
        "/a/two\nlines",                   //
        "/a/'; DROP TABLE files; --",      //
        "/a/\"quotes\" 100% _under_ [x]*", //
        "/a/ends with a space ",           //
        "/a/\xF0\x9F\x93\x81 niñ\u0301o",  // A drawing, and an accent apart from its letter
        "/a/" + std::string(255, 'x'),     // The longest name that Linux allows
    };
    TemporaryFolder folder;
    Paths expected;
    {
        FileIndex index(folder.path());
        for (const auto& name : names) {
            for (const auto& path : {name, name + "/inside"}) { // As a file and as a folder
                index.put(fileEntry(path));
                expected.push_back(path);
            }
        }
    }
    std::sort(expected.begin(), expected.end());

    FileIndex index(folder.path());
    CHECK(findPaths(index) == expected);
    for (const auto& name : names) {
        CAPTURE(name);
        CHECK(findPaths(index, {.folder = name}) == Paths{name + "/inside"});
        index.removeTree(name); // It does not take any other
        expected.erase(std::find(expected.begin(), expected.end(), name));
        expected.erase(std::find(expected.begin(), expected.end(), name + "/inside"));
        CHECK(findPaths(index) == expected);
    }
}

TEST_CASE("a relative path is saved with the current folder in front") {
    TemporaryFolder data;
    TemporaryFolder one;
    TemporaryFolder two;
    const fs::path start = fs::current_path();
    for (const auto* current : {&one, &two}) {
        fs::current_path(current->path());
        FileIndex index(data.path());
        index.put(fileEntry("./notes.txt"));
        index.put(fileEntry("docs/../letter.txt"));
        CHECK(findPaths(index, {.folder = "."}).size() == 2);
    }
    fs::current_path(start);

    auto expected = Paths{(one.path() / "letter.txt").string(), (one.path() / "notes.txt").string(),
                          (two.path() / "letter.txt").string(), (two.path() / "notes.txt").string()};
    std::sort(expected.begin(), expected.end());
    CHECK(findPaths(FileIndex(data.path())) == expected);
}

TEST_CASE("it does not touch the disk until there is something to save") {
    TemporaryFolder folder;
    const fs::path data = folder.path() / "share" / "disksense64";
    {
        FileIndex index(data);
        CHECK(findPaths(index).empty());
        CHECK(findScans(index).empty());
        CHECK(index.flush().reason == "");
        CHECK_FALSE(fs::exists(folder.path() / "share"));

        index.put(fileEntry("/a"));
        CHECK(index.flush().reason == "");
        CHECK(fs::exists(data / "index.sqlite"));
    }
    // The first index left files like this one. Nobody can read them and nobody removes them.
    writeFile(data / "sstable_0_0.dat", "old");
    CHECK(findPaths(FileIndex(data)) == Paths{"/a"});
    CHECK(readFile(data / "sstable_0_0.dat") == "old");
}

#ifndef _WIN32
TEST_CASE("only its owner can read what it saves") {
    TemporaryFolder folder;
    const fs::path data = folder.path() / "disksense64";
    FileIndex(data).put(fileEntry("/a"));
    CHECK(fs::status(data).permissions() == fs::perms::owner_all);

    // Also in a folder that was there and where everyone can enter
    const fs::path file = folder.path() / "index.sqlite";
    const fs::perms onlyOwner = fs::perms::owner_read | fs::perms::owner_write;
    fs::permissions(folder.path(), fs::perms::all);
    FileIndex(folder.path()).put(fileEntry("/a"));
    CHECK(fs::status(file).permissions() == onlyOwner);
    CHECK(fs::status(folder.path()).permissions() == fs::perms::all);

    // What the owner changes stays as they left it
    fs::permissions(file, onlyOwner | fs::perms::group_read);
    FileIndex(folder.path()).put(fileEntry("/b"));
    CHECK(fs::status(file).permissions() == (onlyOwner | fs::perms::group_read));
}

TEST_CASE("the folder above a link is the one of where the link leads") {
    TemporaryFolder folder;
    const fs::path root = fs::canonical(folder.path());
    fs::create_directories(root / "disk" / "photos" / "2026");
    fs::create_directories(root / "home");
    fs::create_directory_symlink(root / "disk" / "photos", root / "home" / "link");
    const std::string above = (root / "home" / "link" / "..").string();
    const Paths expected = {(root / "disk" / "notes.txt").string()};

    FileIndex index(root / "data");
    index.beginScan(above);
    index.put(fileEntry(above + "/notes.txt")); // It is gone from the disk, but the folder before it is not
    index.put(fileEntry(above + "/photos/2026/../../notes.txt"));
    CHECK(index.finishScan().reason == "");
    CHECK(findPaths(index) == expected);
    CHECK(findPaths(index, {.folder = above}) == expected);
    CHECK(findScans(index).at(0).folder == (root / "disk").string());
    index.removePath(above + "/notes.txt");
    CHECK(findPaths(index).empty());

    // A link in any other place is a path like the rest: it is the one that people see
    index.put(fileEntry((root / "home" / "link" / "a.jpg").string()));
    CHECK(findPaths(index) == Paths{(root / "home" / "link" / "a.jpg").string()});
}
#endif

TEST_CASE("without a folder it works in memory, says that it does not save and writes nowhere") {
    TemporaryFolder current;
    const fs::path start = fs::current_path();
    fs::current_path(current.path());
    {
        FileIndex index("");
        CHECK(findPaths(index).empty());
        index.put(fileEntry("/a"));
        CHECK(index.flush().reason == doctest::Contains("cannot be saved"));
        CHECK(findPaths(index) == Paths{"/a"});
    }
    CHECK(readTree(current.path()).empty());
    fs::current_path(start);
}
