#include <doctest/doctest.h>

#include <cerrno>
#include <dirent.h>
#include <fcntl.h>
#include <functional>
#include <set>
#include <string_view>
#include <sys/stat.h>
#include <unistd.h>

#include "tests/unit/scan/scan_support.h"

using State = ScanReport::State;
using test_support::scanFolder;
using test_support::TemporaryFolder;
using test_support::writeFile;
using test_support::writeFiles;

namespace {

// Changes what the system answers to the scanner while it lives. Without it, a test of a file that cannot be read
// would do nothing when root runs it, because root can read everything.
struct ChangedSystem {
    // Each one gives an error, or 0 to do the real work
    std::function<int(std::string_view name, int flags)> open = [](std::string_view, int) { return 0; };
    std::function<int()> read = [] { return 0; };
    std::function<int()> list = [] { return 0; };
    // This one changes the answer
    std::function<void(std::string_view name, struct statx& data)> look = [](std::string_view, struct statx&) {};

    int opens = 0;
    int reads = 0;
    int looks = 0;

    ChangedSystem() { current = this; }
    ~ChangedSystem() { current = nullptr; }
    ChangedSystem(const ChangedSystem&) = delete;
    ChangedSystem& operator=(const ChangedSystem&) = delete;

    static ChangedSystem* current;
};
ChangedSystem* ChangedSystem::current = nullptr;

template <typename Result, typename Real> Result answer(int error, Result failure, Real real) {
    if (error == 0)
        return real();
    errno = error;
    return failure;
}

} // namespace

// NOLINTBEGIN(bugprone-reserved-identifier,cert-dcl37-c,cert-dcl51-cpp): the linker chooses the names
extern "C" {

int __real_openat(int folder, const char* name, int flags, ...);
int __wrap_openat(int folder, const char* name, int flags, ...) {
    ChangedSystem* const system = ChangedSystem::current;
    const int error = system ? ++system->opens, system->open(name, flags) : 0;
    return answer(error, -1, [&] { return __real_openat(folder, name, flags); });
}

// The same function, when it is compiled with the protections of the release
int __wrap___openat_2(int folder, const char* name, int flags) { return __wrap_openat(folder, name, flags); }

ssize_t __real_pread(int file, void* buffer, size_t size, off_t offset);
ssize_t __wrap_pread(int file, void* buffer, size_t size, off_t offset) {
    ChangedSystem* const system = ChangedSystem::current;
    const int error = system ? ++system->reads, system->read() : 0;
    return answer(error, ssize_t{-1}, [&] { return __real_pread(file, buffer, size, offset); });
}

dirent* __real_readdir(DIR* folder);
dirent* __wrap_readdir(DIR* folder) {
    const int error = ChangedSystem::current ? ChangedSystem::current->list() : 0;
    return answer(error, static_cast<dirent*>(nullptr), [&] { return __real_readdir(folder); });
}

int __real_statx(int folder, const char* name, int flags, unsigned mask, struct statx* data);
int __wrap_statx(int folder, const char* name, int flags, unsigned mask, struct statx* data) {
    const int result = __real_statx(folder, name, flags, mask, data);
    if (ChangedSystem* const system = ChangedSystem::current; system && result == 0) {
        ++system->looks;
        system->look(name, *data);
    }
    return result;
}

} // extern "C"
// NOLINTEND(bugprone-reserved-identifier,cert-dcl37-c,cert-dcl51-cpp)

TEST_CASE("one of 200 files cannot be read, and the report counts the other 199 and says why") {
    TemporaryFolder folder;
    writeFiles(folder.path(), 200);
    ChangedSystem system;
    system.open = [](std::string_view name, int) { return name == "117" ? EACCES : 0; };

    const auto scan = scanFolder(folder.path());

    CHECK(scan.report.state == State::Incomplete);
    CHECK(scan.report.files == 199);
    CHECK(scan.events == 199);
    CHECK_FALSE(scan.files.contains("117"));
    REQUIRE(scan.report.unread.size() == 1);
    CHECK(scan.report.unread[0].path == (folder.path() / "117").string());
    CHECK(scan.report.unread[0].reason == std::errc::permission_denied);
}

TEST_CASE("without hashes there is no need to open the files") {
    TemporaryFolder folder;
    writeFiles(folder.path(), 200);
    ChangedSystem system;
    ScanOptions options;
    options.computeHeadTail = false;

    CHECK(scanFolder(folder.path(), options).report.files == 200);
    CHECK(system.opens == 1); // the folder
    CHECK(system.reads == 0);
}

TEST_CASE("each file costs one question, one opening and one reading") {
    TemporaryFolder folder;
    writeFiles(folder.path(), 200);
    ChangedSystem system;

    CHECK(scanFolder(folder.path()).report.files == 200);
    CHECK(system.looks == 200);
    CHECK(system.opens == 201); // with the folder
    CHECK(system.reads == 200);
}

TEST_CASE("a disk that fails in the middle of a file does not give half a hash") {
    TemporaryFolder folder;
    writeFile(folder.path() / "file", std::string(1 << 20, 'x'));
    ChangedSystem system;
    system.read = [&] { return system.reads == 3 ? EIO : 0; };
    ScanOptions options;
    options.computeFullHash = true;

    const auto scan = scanFolder(folder.path(), options);

    CHECK(scan.events == 0);
    REQUIRE(scan.report.unread.size() == 1);
    CHECK(scan.report.unread[0].reason == std::errc::io_error);
}

TEST_CASE("a file that has become shorter is being changed, so its hash would be of something else") {
    TemporaryFolder folder;
    writeFile(folder.path() / "log", "1234");
    ChangedSystem system;
    system.look = [](std::string_view, struct statx& data) { ++data.stx_size; };

    const auto scan = scanFolder(folder.path());

    CHECK(scan.events == 0);
    REQUIRE(scan.report.unread.size() == 1);
    CHECK(scan.report.unread[0].reason == std::errc::device_or_resource_busy);
}

TEST_CASE("if the list of a folder ends with an error, the folder is named and the other ones are read") {
    TemporaryFolder folder;
    writeFiles(folder.path(), 20);
    writeFiles(folder.path() / "sub", 3);
    ChangedSystem system;
    // The folder of the test has 23 names, with "." and "..". The error takes the place of its end
    int names = 0;
    system.list = [&] { return ++names == 24 ? EIO : 0; };

    const auto scan = scanFolder(folder.path());

    CHECK(scan.report.state == State::Incomplete);
    CHECK(scan.report.files == 23);
    REQUIRE(scan.report.unread.size() == 1);
    CHECK(scan.report.unread[0].path == folder.path().string());
    CHECK(scan.report.unread[0].reason == std::errc::io_error);
}

TEST_CASE("a file that somebody deletes before it is opened is not missing") {
    TemporaryFolder folder;
    writeFiles(folder.path(), 3);
    ChangedSystem system;
    system.open = [](std::string_view name, int) { return name == "1" ? ENOENT : 0; };

    const auto scan = scanFolder(folder.path());

    CHECK(scan.report.state == State::Completed);
    CHECK(scan.report.files == 2);
    CHECK(scan.report.unread.empty());
}

TEST_CASE("two files whose numbers only differ over the 32 bits are two files") {
    TemporaryFolder folder;
    writeFile(folder.path() / "january.txt", "the invoice of January");
    writeFile(folder.path() / "june.txt", "the invoice of June");
    ChangedSystem system;
    system.look = [](std::string_view name, struct statx& data) {
        data.stx_ino = name == "june.txt" ? 0x200000080 : 0x100000080;
    };

    const auto scan = scanFolder(folder.path());

    CHECK(scan.files.at("january.txt").fileId == 0x100000080);
    CHECK(scan.files.at("june.txt").fileId == 0x200000080);
}

TEST_CASE("it stays on the disk of the folder, and says what it has not entered") {
    TemporaryFolder folder;
    writeFile(folder.path() / "one.txt", "1");
    writeFile(folder.path() / "mounted" / "two.txt", "2");
    ChangedSystem system;
    system.look = [](std::string_view name, struct statx& data) {
        if (name == "mounted")
            ++data.stx_dev_minor;
    };

    const auto stays = scanFolder(folder.path());
    CHECK(stays.report.state == State::Completed);
    CHECK(stays.report.files == 1);
    CHECK(stays.report.notEntered == std::vector<std::string>{(folder.path() / "mounted").string()});

    ScanOptions options;
    options.crossFileSystems = true;
    const auto crosses = scanFolder(folder.path(), options);
    CHECK(crosses.report.files == 2);
    CHECK(crosses.report.notEntered.empty());
}

TEST_CASE("a file of somebody else is read too, although it is not possible to hide it") {
    TemporaryFolder folder;
    writeFile(folder.path() / "file", "x");
    ChangedSystem system;
    system.open = [](std::string_view, int flags) { return (flags & O_NOATIME) != 0 ? EPERM : 0; };

    const auto scan = scanFolder(folder.path());

    CHECK(scan.report.state == State::Completed);
    CHECK(scan.files.at("file").headTail16);
}

TEST_CASE("cancelling does not wait for the end of a big file") {
    TemporaryFolder folder;
    writeFile(folder.path() / "film.mkv", "");
    std::filesystem::resize_file(folder.path() / "film.mkv", uint64_t{100} << 30);
    Scanner scanner;
    ChangedSystem system;
    system.read = [&] {
        if (system.reads == 5)
            scanner.cancel();
        return 0;
    };
    ScanOptions options;
    options.computeFullHash = true;

    const ScanReport report = scanner.scanVolume(folder.path().string(), options, [](const ScanEvent&) {});

    CHECK(report.state == State::Cancelled);
    CHECK(report.files == 0);
    CHECK(report.unread.empty());
    CHECK(system.reads == 5);
}
