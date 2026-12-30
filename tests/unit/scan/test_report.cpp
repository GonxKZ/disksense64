#include <doctest/doctest.h>

#include <stdexcept>
#include <string>
#include <thread>

#include "tests/unit/scan/scan_support.h"

#ifndef _WIN32
#include <unistd.h>
#endif

namespace fs = std::filesystem;
using State = ScanReport::State;
using test_support::scanFolder;
using test_support::TemporaryFolder;
using test_support::writeFile;
using test_support::writeFiles;

static void ignore(const ScanEvent&) {}

TEST_CASE("the report counts the files and adds up their sizes") {
    TemporaryFolder folder;
    writeFile(folder.path() / "empty", "");
    writeFile(folder.path() / "one", std::string(1000, 'x'));
    writeFile(folder.path() / "sub" / "two", std::string(234, 'x'));

    const ScanReport report = scanFolder(folder.path()).report;

    CHECK(report.state == State::Completed);
    CHECK(report.files == 3);
    CHECK(report.bytes == 1234);
    CHECK(report.unread.empty());
    CHECK(report.notEntered.empty());
}

TEST_CASE("a folder that cannot be opened is not an empty one") {
    TemporaryFolder folder;
    writeFile(folder.path() / "file", "x");
    const std::pair<fs::path, std::errc> examples[] = {
        {folder.path() / "missing", std::errc::no_such_file_or_directory},
        {folder.path() / "file", std::errc::not_a_directory},
        {"", std::errc::no_such_file_or_directory},
    };
    for (const auto& [path, reason] : examples) {
        CAPTURE(path);
        const ScanReport report = Scanner().scanVolume(path.string(), {}, ignore);
        CHECK(report.state == State::Incomplete);
        CHECK(report.files == 0);
        REQUIRE(report.unread.size() == 1);
        CHECK(report.unread[0].path == path.string());
        CHECK(report.unread[0].reason == reason);
    }

    CHECK(scanFolder(folder.path()).report.state == State::Completed);
}

TEST_CASE("cancelling before the scan begins leaves it without files, and the next one has them all") {
    TemporaryFolder folder;
    writeFiles(folder.path(), 500);
    Scanner scanner;

    scanner.cancel();
    const ScanReport cancelled = scanner.scanVolume(folder.path().string(), {}, ignore);
    const ScanReport next = scanner.scanVolume(folder.path().string(), {}, ignore);

    CHECK(cancelled.state == State::Cancelled);
    CHECK(cancelled.files == 0);
    CHECK(next.state == State::Completed);
    CHECK(next.files == 500);
}

TEST_CASE("another thread can cancel the scan, which stops at once") {
    TemporaryFolder folder;
    writeFiles(folder.path(), 200);
    writeFiles(folder.path() / "sub", 200);
    Scanner scanner;
    int files = 0;

    const ScanReport report = scanner.scanVolume(folder.path().string(), {}, [&](const ScanEvent&) {
        if (++files == 100)
            std::jthread([&] { scanner.cancel(); });
    });

    CHECK(report.state == State::Cancelled);
    CHECK(files == 100);
    CHECK(report.files == 100);
    CHECK_FALSE(scanner.isScanning());
}

TEST_CASE("cancelling after the last file changes nothing, because there is nothing left") {
    TemporaryFolder folder;
    writeFile(folder.path() / "the only one", "x");
    Scanner scanner;

    const ScanReport report =
        scanner.scanVolume(folder.path().string(), {}, [&](const ScanEvent&) { scanner.cancel(); });

    CHECK(report.state == State::Completed);
    CHECK(report.files == 1);
}

TEST_CASE("a scanner that is busy says so, and goes on with its scan") {
    TemporaryFolder folder;
    writeFiles(folder.path(), 50);
    Scanner scanner;
    ScanReport second;

    const ScanReport first = scanner.scanVolume(folder.path().string(), {}, [&](const ScanEvent&) {
        CHECK(scanner.isScanning());
        std::jthread([&] {
            second = scanner.scanVolume(folder.path().string(), {},
                                        [](const ScanEvent&) { FAIL_CHECK("the second scan has begun"); });
        });
    });

    CHECK(first.state == State::Completed);
    CHECK(first.files == 50);
    CHECK(second.state == State::Incomplete);
    CHECK(second.files == 0);
    REQUIRE(second.unread.size() == 1);
    CHECK(second.unread[0].reason == std::errc::device_or_resource_busy);
    CHECK_FALSE(scanner.isScanning());
}

TEST_CASE("whoever asks for the scan hears of the errors of its own function") {
    TemporaryFolder folder;
    writeFiles(folder.path() / "a", 5);
    writeFiles(folder.path() / "b", 5);
    Scanner scanner;
    int files = 0;

    CHECK_THROWS_WITH_AS(scanner.scanVolume(folder.path().string(), {},
                                            [&](const ScanEvent&) {
                                                ++files;
                                                throw std::runtime_error("the disk is full");
                                            }),
                         "the disk is full", std::runtime_error);
    CHECK(files == 1);

    struct Another {};
    CHECK_THROWS_AS(scanner.scanVolume(folder.path().string(), {}, [](const ScanEvent&) { throw Another(); }), Another);
    CHECK_FALSE(scanner.isScanning());
    CHECK(scanner.scanVolume(folder.path().string(), {}, ignore).files == 10);
}

TEST_CASE("what somebody deletes during the scan is not missing") {
    TemporaryFolder folder;
    writeFiles(folder.path(), 200);
    writeFiles(folder.path() / "sub", 5);
    int files = 0;

    const ScanReport report = Scanner().scanVolume(folder.path().string(), {}, [&](const ScanEvent& event) {
        if (++files > 1)
            return;
        const bool isFirst = fs::path(event.fileEntry.fullPath).filename() == "0";
        fs::remove(folder.path() / (isFirst ? "1" : "0"));
        fs::remove_all(folder.path() / "sub");
    });

    CHECK(report.state == State::Completed);
    CHECK(report.files == 199);
    CHECK(files == 199);
    CHECK(report.unread.empty());
}

#ifndef _WIN32

TEST_CASE("what cannot be read is named with its reason, and the rest is there") {
    if (geteuid() == 0) {
        MESSAGE("not tried: root can read everything");
        return;
    }
    TemporaryFolder folder;
    writeFiles(folder.path(), 200);
    writeFile(folder.path() / "closed" / "file", "x");
    fs::permissions(folder.path() / "117", fs::perms::none);
    fs::permissions(folder.path() / "closed", fs::perms::none);

    const auto scan = scanFolder(folder.path());
    fs::permissions(folder.path() / "closed", fs::perms::owner_all);

    CHECK(scan.report.state == State::Incomplete);
    CHECK(scan.report.files == 199);
    CHECK_FALSE(scan.files.contains("117"));
    REQUIRE(scan.report.unread.size() == 2);
    CHECK(scan.report.unread[0].path == (folder.path() / "117").string());
    CHECK(scan.report.unread[1].path == (folder.path() / "closed").string());
    for (const UnreadPath& unread : scan.report.unread)
        CHECK(unread.reason == std::errc::permission_denied);
}

#endif
