// What the index does when it cannot use its file, and what is left of it when the program is killed

#include <doctest/doctest.h>

#include <sqlite3.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <csignal>
#include <map>
#include <thread>

#include "tests/support/test_support.h"
#include "tests/unit/index/index_support.h"

namespace fs = std::filesystem;
using namespace test_support;
using doctest::Contains;

namespace {

// SQLite reaches the disk through it while it lives, and it fails when the test says so. It does not wait until the
// data is on the disk: that only matters if the power goes off, and it would be most of the time of these tests.
class FaultyDisk {
public:
    enum class Failure {
        None,
        Full,       // The files cannot grow
        Unwritable, // No write works, nor those that would undo half a change. It happens in a full btrfs disk.
        Gone,       // Nothing can be read or written
        Killed      // The process ends with half of the write done
    };

    FaultyDisk()
        : m_real(sqlite3_vfs_find(nullptr))
        , m_system(*m_real) {
        s_current = this;
        m_system.pNext = nullptr;
        m_system.zName = "faulty";
        m_system.xOpen = open;
        m_system.xDelete = remove;
        sqlite3_vfs_register(&m_system, true);
    }
    ~FaultyDisk() {
        sqlite3_vfs_register(m_real, true);
        sqlite3_vfs_unregister(&m_system);
    }
    FaultyDisk(const FaultyDisk&) = delete;
    FaultyDisk& operator=(const FaultyDisk&) = delete;

    void fail(Failure failure, int writesBefore = 0) {
        m_failure = failure;
        m_writesBefore = writesBefore;
    }
    void repair() { m_failure = Failure::None; }

private:
    bool hasFailed() const { return m_failure != Failure::None && m_writesBefore == 0; }

    // What SQLite calls to use an open file: the functions of the system, and the same ones with some replaced
    struct Functions {
        sqlite3_io_methods faulty; // The first one, because it is the one that the file points to
        sqlite3_io_methods real;
    };
    static const sqlite3_io_methods& real(const sqlite3_file* file) {
        return reinterpret_cast<const Functions*>(file->pMethods)->real;
    }

    static int open(sqlite3_vfs* /*system*/, const char* name, sqlite3_file* file, int flags, int* openedWith) {
        FaultyDisk& disk = *s_current;
        const int result = disk.m_real->xOpen(disk.m_real, name, file, flags, openedWith);
        if (file->pMethods) {
            // The functions of the journal are not those of the index: they do not lock it
            Functions& functions = disk.m_functions[file->pMethods];
            functions = {*file->pMethods, *file->pMethods};
            functions.faulty.xWrite = write;
            functions.faulty.xRead = read;
            functions.faulty.xSync = [](sqlite3_file*, int) { return SQLITE_OK; };
            file->pMethods = &functions.faulty;
        }
        return result;
    }

    static int remove(sqlite3_vfs* /*system*/, const char* name, int /*waitForDisk*/) {
        return s_current->m_real->xDelete(s_current->m_real, name, false);
    }

    static int write(sqlite3_file* file, const void* data, int size, sqlite3_int64 offset) {
        FaultyDisk& disk = *s_current;
        if (!disk.hasFailed()) {
            --disk.m_writesBefore;
            return real(file).xWrite(file, data, size, offset);
        }
        if (disk.m_failure == Failure::Full) {
            sqlite3_int64 end = 0;
            real(file).xFileSize(file, &end);
            return offset + size <= end ? real(file).xWrite(file, data, size, offset) : SQLITE_FULL;
        }
        if (disk.m_failure == Failure::Killed) {
            real(file).xWrite(file, data, size / 2, offset);
            kill(getpid(), SIGKILL);
        }
        return SQLITE_IOERR_WRITE;
    }

    static int read(sqlite3_file* file, void* data, int size, sqlite3_int64 offset) {
        const FaultyDisk& disk = *s_current;
        if (disk.hasFailed() && disk.m_failure == Failure::Gone)
            return SQLITE_IOERR_READ;
        return real(file).xRead(file, data, size, offset);
    }

    inline static FaultyDisk* s_current = nullptr;

    sqlite3_vfs* m_real;
    sqlite3_vfs m_system;
    std::map<const sqlite3_io_methods*, Functions> m_functions;
    Failure m_failure = Failure::None;
    int m_writesBefore = 0;
};

} // namespace

// Runs the SQL on the file without the index. It gives the first column of the rows, one after another.
static std::string runOnFile(const fs::path& folder, const char* sql) {
    sqlite3* connection = nullptr;
    REQUIRE(sqlite3_open((folder / "index.sqlite").c_str(), &connection) == SQLITE_OK);
    std::string answer;
    const auto add = [](void* result, int, char** values, char**) {
        *static_cast<std::string*>(result) += values[0];
        return 0;
    };
    CHECK(sqlite3_exec(connection, sql, add, &answer, nullptr) == SQLITE_OK);
    sqlite3_close(connection);
    return answer;
}

// "ok" if SQLite finds nothing wrong after looking at all of it
static std::string checkFile(const fs::path& folder) {
    return runOnFile(folder, "PRAGMA integrity_check; PRAGMA foreign_key_check");
}

static void saveOldScan(const fs::path& folder) {
    FileIndex index(folder);
    index.beginScan("/a");
    index.put(fileEntry("/a/gone"));
    index.put(fileEntry("/a/kept"));
    CHECK(index.finishScan().reason == "");
}

// It needs several groups, so that the failures can also fall between them
static IndexError scanAgain(FileIndex& index) {
    index.beginScan("/a");
    index.put(fileEntry("/a/kept"));
    index.flush();
    for (int i = 0; i < 40; ++i)
        index.put(fileEntry("/a/new/" + std::to_string(i) + std::string(100, 'x')));
    index.flush();
    return index.finishScan();
}

TEST_CASE("if the disk fills up, it says so, this run keeps seeing everything and the file stays as it was") {
    FaultyDisk disk;
    int writes = 0;
    for (bool isFull = true; isFull; ++writes) { // Any of the writes can be the first one that does not fit
        CAPTURE(writes);
        TemporaryFolder folder;
        saveOldScan(folder.path());
        {
            disk.fail(FaultyDisk::Failure::Full, writes);
            FileIndex index(folder.path());
            const IndexError error = scanAgain(index);
            isFull = static_cast<bool>(error);
            if (isFull) {
                const std::string file = (folder.path() / "index.sqlite").string();
                CHECK(error.reason == "The index cannot be saved in " + file + ": database or disk is full");
                CHECK(index.put(fileEntry("/b")).reason == error.reason);
                CHECK(index.removePath("/b").reason == error.reason);
            }
            CHECK(findPaths(index).size() == 41);
            CHECK(findPaths(index, {.name = "gone"}).empty());
            const auto scans = findScans(index);
            REQUIRE(scans.size() == 2);
            CHECK(scans[1].state == ScanState::Completed);
            CHECK(scans[1].files == 41);
        }

        disk.repair(); // There is room again
        CHECK(checkFile(folder.path()) == "ok");
        FileIndex next(folder.path());
        CHECK(findScans(next).at(0).state == ScanState::Completed);
        CHECK(findPaths(next, {.name = "gone"}).size() == (isFull ? 1 : 0));
        CHECK(scanAgain(next).reason == "");
        CHECK(findPaths(next).size() == 41);
    }
    CHECK(writes > 20);
}

TEST_CASE("if nothing can be written, it says what this run stops seeing and the file stays whole") {
    FaultyDisk disk;
    int losses = 0;
    int writes = 0;
    for (bool hasFailed = true; hasFailed; ++writes) {
        CAPTURE(writes);
        TemporaryFolder folder;
        saveOldScan(folder.path());
        {
            disk.fail(FaultyDisk::Failure::Unwritable, writes);
            FileIndex index(folder.path());
            const IndexError error = scanAgain(index);
            hasFailed = static_cast<bool>(error);
            const auto scans = findScans(index);
            const bool hasLost = scans.size() == 1;
            CHECK((error.reason == Contains("What it had cannot be read either")) == hasLost);
            // A scan that has lost some of its files did not end well
            CHECK((scans.back().state != ScanState::Completed || scans.back().files == 41));
            losses += hasLost;
        }

        disk.repair();
        CHECK(checkFile(folder.path()) == "ok");
        FileIndex next(folder.path());
        CHECK(findScans(next).at(0).state == ScanState::Completed);
        CHECK(findPaths(next, {.name = "gone"}).size() == (hasFailed ? 1 : 0));
    }
    CHECK(losses > 0);
}

TEST_CASE("a program that is killed while it saves leaves the file whole, with the last scan that ended") {
    FaultyDisk disk;
    int writes = 0;
    for (bool isKilled = true; isKilled; ++writes) {
        CAPTURE(writes);
        TemporaryFolder folder;
        saveOldScan(folder.path());

        const pid_t child = fork();
        REQUIRE(child >= 0);
        if (child == 0) {
            disk.fail(FaultyDisk::Failure::Killed, writes);
            FileIndex index(folder.path());
            scanAgain(index);
            _exit(0);
        }
        int status = 0;
        REQUIRE(waitpid(child, &status, 0) == child);
        isKilled = WIFSIGNALED(status);

        CHECK(checkFile(folder.path()) == "ok");
        const FileIndex index(folder.path());
        const auto scans = findScans(index);
        CHECK(scans.at(0).state == ScanState::Completed);
        CHECK(scans.at(0).files == 2);
        if (isKilled) {
            CHECK(findPaths(index, {.name = "gone"}) == Paths{"/a/gone"});
            CHECK((scans.size() == 1 || scans[1].state == ScanState::Unfinished));
        } else {
            CHECK(findPaths(index).size() == 41);
            CHECK(scans.at(1).state == ScanState::Completed);
        }
    }
    CHECK(writes > 20);
}

TEST_CASE("if the disk goes away in the middle of a scan, what the scan finds is not lost") {
    FaultyDisk disk;
    TemporaryFolder folder;
    FileIndex index(folder.path());
    index.put(fileEntry("/a/old"));
    index.beginScan("/a");
    index.put(fileEntry("/a/1"));
    disk.fail(FaultyDisk::Failure::Gone);
    index.put(fileEntry("/a/2"));

    CHECK(index.finishScan().reason == Contains("disk I/O error"));
    CHECK(findPaths(index) == Paths{"/a/1", "/a/2"});
    CHECK(findScans(index).at(0).files == 2);
}

TEST_CASE("without permission it can be read, and saving gives the reason") {
    if (geteuid() == 0) {
        MESSAGE("root can write anywhere: there is nothing to check");
        return;
    }
    TemporaryFolder folder;
    saveOldScan(folder.path());
    fs::permissions(folder.path(), fs::perms::owner_read | fs::perms::owner_exec);
    {
        FileIndex index(folder.path());
        CHECK(findPaths(index) == Paths{"/a/gone", "/a/kept"});
        index.put(fileEntry("/a/new"));
        CHECK(index.flush().reason == "The index cannot be saved in " + (folder.path() / "index.sqlite").string() +
                                          ": attempt to write a readonly database");
        CHECK(findPaths(index) == Paths{"/a/gone", "/a/kept", "/a/new"});
    }
    fs::permissions(folder.path(), fs::perms::owner_all);
    CHECK(findPaths(FileIndex(folder.path())) == Paths{"/a/gone", "/a/kept"});

    fs::permissions(folder.path() / "index.sqlite", fs::perms::none);
    CHECK(FileIndex(folder.path()).find({}, [](const FileEntry&) { return true; }).reason ==
          Contains("Permission denied"));
}

TEST_CASE("a folder that cannot exist gives the reason") {
    TemporaryFolder folder;
    writeFile(folder.path() / "file", "not a folder");
    FileIndex index(folder.path() / "file" / "data");
    CHECK(findPaths(index).empty());
    index.put(fileEntry("/a"));
    CHECK(index.flush().reason == Contains("Not a directory"));
    CHECK(findPaths(index) == Paths{"/a"});
    CHECK(readFile(folder.path() / "file") == "not a folder");
}

// Whatever is in the file, it is not taken for an empty index and nobody writes on it
static void checkUnusable(const fs::path& folder, const std::string& reason) {
    CAPTURE(reason);
    const std::string before = readFile(folder / "index.sqlite");
    {
        FileIndex index(folder);
        std::vector<ScanRecord> scans;
        CHECK(index.find({.order = FileOrder::Size}, [](const FileEntry&) { return true; }).reason ==
              Contains(reason.c_str()));
        CHECK(index.scans("", scans).reason == Contains("cannot be read"));

        index.beginScan("/a");
        index.put(fileEntry("/a/new"));
        CHECK(index.finishScan().reason == Contains(reason.c_str()));
        CHECK(findPaths(index, {.name = "new"}) == Paths{"/a/new"});
        CHECK(findScans(index).back().files == 1);
    }
    CHECK(readFile(folder / "index.sqlite") == before);
}

TEST_CASE("a file that is not an index, or is damaged, is neither used nor changed") {
    TemporaryFolder folder;
    const fs::path file = folder.path() / "index.sqlite";
    writeFile(file, std::string(10000, 'x'));
    checkUnusable(folder.path(), "file is not a database");

    fs::remove(file);
    {
        FileIndex index(folder.path());
        for (int i = 0; i < 2000; ++i)
            index.put(fileEntry("/a/" + std::to_string(i), i));
    }
    std::string content = readFile(file);
    std::fill(content.begin() + 4096, content.end(), '\xFF'); // All but the first page
    writeFile(file, content);
    checkUnusable(folder.path(), "malformed");
}

TEST_CASE("the index of a newer version is neither used nor changed") {
    TemporaryFolder folder;
    saveOldScan(folder.path());
    runOnFile(folder.path(), "PRAGMA user_version = 2");
    checkUnusable(folder.path(), "another version");
}

TEST_CASE("a file that someone has prepared cannot call the functions of the program") {
    TemporaryFolder folder;
    runOnFile(folder.path(), "CREATE VIEW files AS SELECT 1 AS id, accepts_name('a', NULL) AS path;"
                             "PRAGMA user_version = 1");
    CHECK(FileIndex(folder.path()).find({}, [](const FileEntry&) { return true; }).reason ==
          Contains("unsafe use of accepts_name()"));
}

TEST_CASE("hashes of an algorithm that this version does not know are not given") {
    TemporaryFolder folder;
    {
        FileIndex index(folder.path());
        FileEntry entry = fileEntry("/a");
        entry.headTail16 = std::vector<uint8_t>(32, 1);
        entry.contentHash = std::vector<uint8_t>(32, 2);
        index.put(entry);
    }
    runOnFile(folder.path(), "UPDATE files SET algorithm = 2");

    const auto entries = find(FileIndex(folder.path()));
    REQUIRE(entries.size() == 1);
    CHECK_FALSE(entries[0].headTail16.has_value());
    CHECK_FALSE(entries[0].contentHash.has_value());
}

TEST_CASE("while another program saves, it waits for its turn") {
    TemporaryFolder folder;
    saveOldScan(folder.path());
    sqlite3* other = nullptr;
    REQUIRE(sqlite3_open((folder.path() / "index.sqlite").c_str(), &other) == SQLITE_OK);
    REQUIRE(sqlite3_exec(other, "BEGIN IMMEDIATE", nullptr, nullptr, nullptr) == SQLITE_OK);

    std::string reason = "it has not ended";
    std::thread thread([&] {
        FileIndex index(folder.path());
        index.put(fileEntry("/a/new"));
        reason = index.flush().reason;
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(200)); // It can already read the file, but not save
    CHECK(sqlite3_exec(other, "COMMIT", nullptr, nullptr, nullptr) == SQLITE_OK);
    thread.join();
    sqlite3_close(other);

    CHECK(reason == "");
    CHECK(findPaths(FileIndex(folder.path())) == Paths{"/a/gone", "/a/kept", "/a/new"});
}

TEST_CASE("two programs that save at the same time wait for each other") {
    TemporaryFolder folder;
    const auto save = [&](const std::string& name) {
        FileIndex index(folder.path());
        std::string reasons;
        for (int i = 0; i < 30; ++i) {
            index.put(fileEntry(name + std::to_string(i)));
            reasons += index.flush().reason;
        }
        return reasons;
    };
    std::string other;
    std::thread thread([&] { other = save("/b/"); });
    CHECK(save("/a/") == "");
    thread.join();
    CHECK(other == "");
    CHECK(findPaths(FileIndex(folder.path())).size() == 60);
}
