#ifndef _WIN32 // The dates and the numbers are compared with the ones that Linux gives

#include <doctest/doctest.h>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include "tests/unit/scan/scan_support.h"

namespace fs = std::filesystem;
using test_support::scanFolder;
using test_support::TemporaryFolder;
using test_support::writeFile;

// 2020-01-01 00:00:00 UTC, as Linux counts it and as Windows does
static constexpr time_t YEAR_2020 = 1577836800;
static constexpr uint64_t YEAR_2020_WINDOWS = 132223104000000000;

static struct stat statusOf(const fs::path& path) {
    struct stat status{};
    REQUIRE(lstat(path.c_str(), &status) == 0);
    return status;
}

static void setDates(const fs::path& path, timespec access, timespec modification) {
    const timespec dates[] = {access, modification};
    REQUIRE(utimensat(AT_FDCWD, path.c_str(), dates, 0) == 0);
}

TEST_CASE("the dates are in the unit of the model: 100 ns since 1601") {
    TemporaryFolder folder;
    const fs::path path = folder.path() / "file";
    writeFile(path, "x");
    setDates(path, {YEAR_2020, 0}, {YEAR_2020 + 1, 200});

    const FileTimestamps dates = scanFolder(folder.path()).files.at("file").timestamps;

    CHECK(dates.lastAccessTime == YEAR_2020_WINDOWS);
    CHECK(dates.lastWriteTime == YEAR_2020_WINDOWS + 10'000'000 + 2);
    // The file and its last change are from today
    const uint64_t yearOf2026 = YEAR_2020_WINDOWS + 6 * 365 * 24 * 3600 * uint64_t{10'000'000};
    CHECK(dates.changeTime > yearOf2026);
    CHECK((dates.creationTime > yearOf2026 || dates.creationTime == 0)); // not every disk keeps it
    CHECK(dates.creationTime <= dates.changeTime);
}

TEST_CASE("the size on the disk is what the file really takes up") {
    TemporaryFolder folder;
    writeFile(folder.path() / "full", std::string(100000, 'x'));
    writeFile(folder.path() / "sparse", "x");
    constexpr uint64_t SIZE = uint64_t{5} << 30;
    fs::resize_file(folder.path() / "sparse", SIZE);

    const auto scan = scanFolder(folder.path());

    for (const auto& [path, entry] : scan.files) {
        CAPTURE(path);
        CHECK(entry.sizeOnDisk == static_cast<uint64_t>(statusOf(folder.path() / path).st_blocks) * 512);
    }
    const FileEntry& sparse = scan.files.at("sparse");
    CHECK(sparse.sizeLogical == SIZE);
    CHECK(sparse.sizeOnDisk < 1 << 20);
    CHECK(sparse.attributes.sparse);
    CHECK_FALSE(scan.files.at("full").attributes.sparse);
}

TEST_CASE("the disk and the number of a file are the ones of the system") {
    TemporaryFolder folder;
    writeFile(folder.path() / "real.txt", "hello");
    writeFile(folder.path() / "another.txt", "hello");
    fs::create_hard_link(folder.path() / "real.txt", folder.path() / "hard link.txt");

    const auto scan = scanFolder(folder.path());

    REQUIRE(scan.files.size() == 3);
    for (const auto& [path, entry] : scan.files) {
        CAPTURE(path);
        const struct stat status = statusOf(folder.path() / path);
        CHECK(entry.volumeId == status.st_dev);
        CHECK(entry.fileId == status.st_ino);
    }
    CHECK(scan.files.at("hard link.txt").fileId == scan.files.at("real.txt").fileId);
    CHECK(scan.files.at("another.txt").fileId != scan.files.at("real.txt").fileId);
}

TEST_CASE("the attributes say if a file is hidden or cannot be changed") {
    TemporaryFolder folder;
    writeFile(folder.path() / ".hidden", "x");
    writeFile(folder.path() / "read only", "x");
    fs::permissions(folder.path() / "read only", fs::perms::owner_read);

    const auto scan = scanFolder(folder.path());

    CHECK(scan.files.at(".hidden").attributes.hidden);
    CHECK_FALSE(scan.files.at(".hidden").attributes.readOnly);
    CHECK_FALSE(scan.files.at("read only").attributes.hidden);
    CHECK(scan.files.at("read only").attributes.readOnly);
}

TEST_CASE("reading a file does not change the date of its last access") {
    TemporaryFolder folder;
    writeFile(folder.path() / "sub" / "file", std::string(100000, 'x'));
    for (const char* name : {"sub/file", "sub"})
        setDates(folder.path() / name, {YEAR_2020, 0}, {YEAR_2020 + 1, 0});
    ScanOptions options;
    options.computeFullHash = true;

    const auto scan = scanFolder(folder.path(), options);

    CHECK(scan.files.at("sub/file").contentHash);
    for (const char* name : {"sub/file", "sub"}) {
        CAPTURE(name);
        CHECK(statusOf(folder.path() / name).st_atim.tv_sec == YEAR_2020);
    }
}

#endif
