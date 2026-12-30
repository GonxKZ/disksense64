#include <doctest/doctest.h>

#include "platform/util/files.h"
#include "tests/support/test_support.h"
#include "tests/unit/platform/cut_process.h"
#include "tests/unit/platform/old_disk.h"

#include <csignal>
#include <functional>

#include <fcntl.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <sys/xattr.h>
#include <unistd.h>

namespace fs = std::filesystem;
using platform::FileKind;
using platform::FileStatus;
using platform::Place;
using test_support::readFile;
using test_support::readTree;
using test_support::TemporaryFolder;
using test_support::writeFile;

namespace {

Place placeAt(const fs::path& path) {
    Place place;
    REQUIRE_FALSE(Place::open(path, place));
    return place;
}

struct stat systemStatus(const fs::path& path) {
    struct stat status{};
    REQUIRE(lstat(path.c_str(), &status) == 0);
    return status;
}

// Runs it in another process, for what cannot be put back afterwards
bool inChild(const std::function<bool()>& check) {
    const pid_t child = fork();
    REQUIRE(child >= 0);
    if (child == 0)
        _exit(check() ? 0 : 1);
    int status = 0;
    REQUIRE(waitpid(child, &status, 0) == child);
    return status == 0;
}

} // namespace

TEST_CASE("the identity is what the system says of the file, with the date in the unit of the model") {
    const TemporaryFolder folder;
    const fs::path file = folder.path() / "a";
    writeFile(file, "content");
    const timespec times[] = {{0, UTIME_OMIT}, {1'000'000'000, 123'456'789}};
    REQUIRE(utimensat(AT_FDCWD, file.c_str(), times, 0) == 0);
    const struct stat expected = systemStatus(file);

    FileStatus status;
    REQUIRE_FALSE(platform::look_at(file, status));
    CHECK(status.identity.device == expected.st_dev);
    CHECK(status.identity.file == expected.st_ino);
    CHECK(status.identity.size == 7);
    CHECK(status.identity.modified == (1'000'000'000ULL + 11'644'473'600ULL) * 10'000'000ULL + 1'234'567ULL);
    CHECK(status.allocated == static_cast<std::uint64_t>(expected.st_blocks) * 512);
    CHECK(status.permissions == (expected.st_mode & 07777));
    CHECK(status.owner == expected.st_uid);
    CHECK(status.group == expected.st_gid);
}

TEST_CASE("a link is looked at, moved and removed without touching what it points to") {
    const TemporaryFolder folder;
    writeFile(folder.path() / "target", "content");
    fs::create_symlink(folder.path() / "target", folder.path() / "link");
    FileStatus status;
    REQUIRE_FALSE(platform::look_at(folder.path() / "link", status));
    CHECK(status.kind == FileKind::link);

    CHECK_FALSE(platform::move_without_replacing(placeAt(folder.path() / "link"), placeAt(folder.path() / "moved")));
    CHECK(fs::read_symlink(folder.path() / "moved") == folder.path() / "target");
    CHECK_FALSE(platform::remove_name(placeAt(folder.path() / "moved")));
    CHECK(readFile(folder.path() / "target") == "content");
}

TEST_CASE("a link takes up a place, even if it points nowhere") {
    const TemporaryFolder folder;
    writeFile(folder.path() / "a", "content");
    fs::create_symlink("/does/not/exist", folder.path() / "link");
    CHECK(platform::move_without_replacing(placeAt(folder.path() / "a"), placeAt(folder.path() / "link")) ==
          std::errc::file_exists);
    CHECK(platform::copy_to(placeAt(folder.path() / "a"), placeAt(folder.path() / "link")) == std::errc::file_exists);
    CHECK_FALSE(fs::exists("/does/not/exist"));
}

TEST_CASE("a place stays in its folder when somebody changes the way to it") {
    const TemporaryFolder folder;
    writeFile(folder.path() / "shared/a", "mine");
    writeFile(folder.path() / "victim/a", "theirs");
    const Place place = placeAt(folder.path() / "shared/a");
    fs::rename(folder.path() / "shared", folder.path() / "hidden");
    fs::create_directory_symlink(folder.path() / "victim", folder.path() / "shared");

    CHECK_FALSE(platform::remove_name(place));

    CHECK(readFile(folder.path() / "victim/a") == "theirs");
    CHECK_FALSE(fs::exists(folder.path() / "hidden/a"));
}

TEST_CASE("the path of a place does not have links in the middle") {
    const TemporaryFolder folder;
    writeFile(folder.path() / "real/a", "content");
    fs::create_directory_symlink("real", folder.path() / "link");
    CHECK(placeAt(folder.path() / "link/a").path() == fs::canonical(folder.path()) / "real/a");
    CHECK(placeAt(folder.path() / "real/").path() == fs::canonical(folder.path()) / "real");
}

TEST_CASE("where the disk cannot refuse to replace, it is not replaced either") {
    const TemporaryFolder folder;
    writeFile(folder.path() / "a", "mine");
    writeFile(folder.path() / "photos/one", "one");
    fs::create_symlink("/does/not/exist", folder.path() / "link");
    writeFile(folder.path() / "taken", "theirs");
    fs::create_directory(folder.path() / "taken folder");
    CHECK(inChild([&] {
        const auto move = [&](const char* from, const char* to) {
            return platform::move_without_replacing(placeAt(folder.path() / from), placeAt(folder.path() / to));
        };
        return test_support::pretendOldDisk() && !move("a", "b") && !move("photos", "pictures") &&
               !move("link", "links") && move("b", "taken") == std::errc::file_exists &&
               move("pictures", "taken") == std::errc::file_exists &&
               move("pictures", "taken folder") == std::errc::file_exists &&
               move("pictures", "pictures/inside") == std::errc::invalid_argument &&
               move("nothing", "c") == std::errc::no_such_file_or_directory;
    }));
    CHECK(readFile(folder.path() / "b") == "mine");
    CHECK(systemStatus(folder.path() / "b").st_nlink == 1);
    CHECK(fs::read_symlink(folder.path() / "links") == fs::path("/does/not/exist"));
    fs::remove(folder.path() / "links");
    CHECK(readTree(folder.path()) == std::map<std::string, std::string>{{"b", "mine"},
                                                                        {"pictures", "(folder)"},
                                                                        {"pictures/one", "one"},
                                                                        {"taken", "theirs"},
                                                                        {"taken folder", "(folder)"}});
}

TEST_CASE("where the disk cannot exchange two files in one step, it takes more") {
    const TemporaryFolder folder;
    writeFile(folder.path() / "aside", "new");
    writeFile(folder.path() / "file", "old");
    CHECK(inChild([&] {
        return test_support::pretendOldDisk() &&
               !platform::exchange(placeAt(folder.path() / "aside"), placeAt(folder.path() / "file"));
    }));
    CHECK(readTree(folder.path()) == std::map<std::string, std::string>{{"aside", "old"}, {"file", "new"}});
}

TEST_CASE("an exchange in several steps can be cut at any of them, and it is mended") {
    for (int cut = 1;; ++cut) {
        CAPTURE(cut);
        const TemporaryFolder folder;
        const Place aside = placeAt(folder.path() / "aside");
        const Place file = placeAt(folder.path() / "file");
        writeFile(folder.path() / "aside", "new");
        writeFile(folder.path() / "file", "old");
        const bool wasCut = test_support::cutAt(cut, [&] {
            if (!test_support::pretendOldDisk() || platform::exchange(aside, file))
                _exit(1);
        });

        CHECK_FALSE(platform::mend_exchange(aside, file));

        const auto after = readTree(folder.path());
        const std::map<std::string, std::string> untouched{{"aside", "new"}, {"file", "old"}};
        const std::map<std::string, std::string> finished{{"aside", "old"}, {"file", "new"}};
        CHECK((after == untouched || after == finished));
        CHECK(systemStatus(folder.path() / "aside").st_nlink == 1);
        CHECK(systemStatus(folder.path() / "file").st_nlink == 1);
        if (!wasCut) {
            CHECK(after == finished);
            CHECK(cut > 4); // three moves, and one of them needs two steps
            break;
        }
    }
}

TEST_CASE("a move in several steps can be cut at any of them, and it is finished or has not begun") {
    for (int cut = 1;; ++cut) {
        CAPTURE(cut);
        const TemporaryFolder folder;
        const Place from = placeAt(folder.path() / "a");
        const Place to = placeAt(folder.path() / "b");
        const Place hidden = placeAt(folder.path() / "hidden");
        writeFile(folder.path() / "a", "content");
        const bool wasCut = test_support::cutAt(cut, [&] {
            if (!test_support::pretendOldDisk() || platform::move_without_replacing(from, to, hidden))
                _exit(1);
        });
        // It is never without a name that somebody can see
        const auto before = readTree(folder.path());
        CHECK((before.contains("a") || before.contains("b")));

        CHECK_FALSE(platform::finish_move(from, to, hidden));

        const auto after = readTree(folder.path());
        const std::map<std::string, std::string> finished{{"b", "content"}};
        CHECK((after == finished || after == std::map<std::string, std::string>{{"a", "content"}}));
        if (!wasCut) {
            CHECK(after == finished);
            CHECK(cut > 3);
            break;
        }
    }
}

TEST_CASE("so can the move of a folder, whether it was hidden or not") {
    for (const bool from_hidden : {false, true}) {
        for (int cut = 1;; ++cut) {
            CAPTURE(cut);
            CAPTURE(from_hidden);
            const TemporaryFolder folder;
            const Place from = placeAt(folder.path() / "a");
            const Place to = placeAt(folder.path() / "b");
            const Place hidden = placeAt(folder.path() / "hidden");
            writeFile(folder.path() / "a/inside", "content");
            const bool wasCut = test_support::cutAt(cut, [&] {
                if (!test_support::pretendOldDisk() ||
                    (from_hidden ? platform::show(from, to) : platform::move_without_replacing(from, to, hidden)))
                    _exit(1);
            });

            if (from_hidden)
                CHECK_FALSE(platform::finish_showing(from, to));
            else
                CHECK_FALSE(platform::finish_move(from, to, hidden));

            // Without the empty folder that the disk needed
            CHECK(fs::exists(folder.path() / "a") != fs::exists(folder.path() / "b"));
            CHECK(readFile(folder.path() / (fs::exists(folder.path() / "b") ? "b/inside" : "a/inside")) == "content");
            if (!wasCut) {
                CHECK(fs::exists(folder.path() / "b"));
                CHECK(cut > 2);
                break;
            }
        }
    }
}

TEST_CASE("two files are not a move that was cut, however much they look the same") {
    const TemporaryFolder folder;
    writeFile(folder.path() / "a", "content");
    writeFile(folder.path() / "b", "content");
    const auto finish = [&](const char* from, const char* to) {
        return platform::finish_move(placeAt(folder.path() / from), placeAt(folder.path() / to),
                                     placeAt(folder.path() / "hidden"));
    };
    CHECK_FALSE(finish("a", "b"));
    CHECK_FALSE(finish("a", "nothing"));
    CHECK_FALSE(finish("nothing", "b"));
    CHECK_FALSE(platform::finish_showing(placeAt(folder.path() / "a"), placeAt(folder.path() / "b")));
    CHECK(readTree(folder.path()) == std::map<std::string, std::string>{{"a", "content"}, {"b", "content"}});
}

TEST_CASE("what somebody saves with the old name in the middle of a move goes back to it") {
    const TemporaryFolder folder;
    const Place from = placeAt(folder.path() / "a");
    const Place to = placeAt(folder.path() / "b");
    const Place hidden = placeAt(folder.path() / "hidden");
    writeFile(folder.path() / "b", "mine");
    writeFile(folder.path() / "hidden", "from somebody else");

    SUBCASE("if it is free") {
        CHECK_FALSE(platform::finish_move(from, to, hidden));
        CHECK(readTree(folder.path()) ==
              std::map<std::string, std::string>{{"a", "from somebody else"}, {"b", "mine"}});
    }
    SUBCASE("or next to it, if they have saved another one") {
        writeFile(folder.path() / "a", "the last one");
        CHECK_FALSE(platform::finish_move(from, to, hidden));
        auto tree = readTree(folder.path());
        CHECK(tree.size() == 3);
        CHECK(tree["a"] == "the last one");
        CHECK(tree["b"] == "mine");
        tree.erase("a");
        tree.erase("b");
        CHECK(tree.begin()->first.starts_with("a."));
        CHECK(tree.begin()->second == "from somebody else");
    }
}

TEST_CASE("a name goes away only if it is the one of that file") {
    const TemporaryFolder folder;
    writeFile(folder.path() / "a", "mine");
    writeFile(folder.path() / "b", "theirs");
    FileStatus status;
    REQUIRE_FALSE(platform::look_at(folder.path() / "a", status));
    const auto remove = [&](const char* name) {
        return platform::remove_name_of(status.identity, placeAt(folder.path() / name),
                                        placeAt(folder.path() / "hidden"));
    };
    CHECK(remove("b") == std::errc::no_such_file_or_directory);
    CHECK(remove("nothing") == std::errc::no_such_file_or_directory);
    CHECK_FALSE(remove("a"));
    CHECK(readTree(folder.path()) == std::map<std::string, std::string>{{"b", "theirs"}});
}

TEST_CASE("a copy keeps the permissions, the exact date and the attributes") {
    const TemporaryFolder folder;
    const fs::path file = folder.path() / "a";
    writeFile(file, "content");
    REQUIRE(setxattr(file.c_str(), "user.origin", "https://example.org", 19, 0) == 0);
    REQUIRE(chmod(file.c_str(), 04751) == 0);
    const timespec times[] = {{0, UTIME_OMIT}, {1'000'000'000, 123'456'789}};
    REQUIRE(utimensat(AT_FDCWD, file.c_str(), times, 0) == 0);

    REQUIRE_FALSE(platform::copy_to(placeAt(file), placeAt(folder.path() / "b")));

    const struct stat copy = systemStatus(folder.path() / "b");
    CHECK((copy.st_mode & 07777) == 04751);
    CHECK(copy.st_mtim.tv_sec == 1'000'000'000);
    CHECK(copy.st_mtim.tv_nsec == 123'456'789);
    platform::FileDetails details;
    REQUIRE_FALSE(platform::read_details(placeAt(folder.path() / "b"), details));
    CHECK(details.seconds == 1'000'000'000);
    CHECK(details.nanoseconds == 123'456'789);
    CHECK(details.attributes["user.origin"] == "https://example.org");
}

TEST_CASE("the details of a file can be given to another") {
    const TemporaryFolder folder;
    writeFile(folder.path() / "a", "content");
    writeFile(folder.path() / "b", "content");
    REQUIRE(setxattr((folder.path() / "b").c_str(), "user.old", "x", 1, 0) == 0);
    const platform::FileDetails details{1'000'000'000, 123'456'789, {{"user.label", "holidays"}}};
    REQUIRE_FALSE(platform::write_details(placeAt(folder.path() / "b"), details));
    platform::FileDetails written;
    REQUIRE_FALSE(platform::read_details(placeAt(folder.path() / "b"), written));
    // The system can add its own, such as the one of SELinux
    CHECK(written.seconds == details.seconds);
    CHECK(written.nanoseconds == details.nanoseconds);
    CHECK(written.attributes["user.label"] == "holidays");
    CHECK_FALSE(written.attributes.contains("user.old"));
}

TEST_CASE("links and empty folders are copied too, and full folders are not") {
    const TemporaryFolder folder;
    fs::create_symlink("some/target", folder.path() / "link");
    fs::create_directory(folder.path() / "empty");
    REQUIRE(chmod((folder.path() / "empty").c_str(), 0710) == 0);
    writeFile(folder.path() / "full/a", "content");

    CHECK_FALSE(platform::copy_to(placeAt(folder.path() / "link"), placeAt(folder.path() / "link copy")));
    CHECK(fs::read_symlink(folder.path() / "link copy") == fs::path("some/target"));
    bool same = false;
    CHECK_FALSE(platform::compare(placeAt(folder.path() / "link"), placeAt(folder.path() / "link copy"), same));
    CHECK(same);
    CHECK_FALSE(platform::copy_to(placeAt(folder.path() / "empty"), placeAt(folder.path() / "empty copy")));
    CHECK((systemStatus(folder.path() / "empty copy").st_mode & 07777) == 0710);
    CHECK(platform::copy_to(placeAt(folder.path() / "full"), placeAt(folder.path() / "full copy")) ==
          std::errc::directory_not_empty);
    CHECK_FALSE(fs::exists(folder.path() / "full copy"));
}

TEST_CASE("copying a pipe is an error, not a wait without end") {
    const TemporaryFolder folder;
    REQUIRE(mkfifo((folder.path() / "pipe").c_str(), 0600) == 0);
    CHECK(platform::copy_to(placeAt(folder.path() / "pipe"), placeAt(folder.path() / "copy")));
    CHECK_FALSE(fs::exists(folder.path() / "copy"));
    bool same = false;
    CHECK(platform::compare(placeAt(folder.path() / "pipe"), placeAt(folder.path() / "pipe"), same));
}

TEST_CASE("a copy that does not fit leaves nothing") {
    const TemporaryFolder folder;
    writeFile(folder.path() / "a", std::string(100'000, 'a'));
    CHECK(inChild([&] {
        const rlimit small{4096, 4096};
        std::signal(SIGXFSZ, SIG_IGN);
        return setrlimit(RLIMIT_FSIZE, &small) == 0 &&
               platform::copy_to(placeAt(folder.path() / "a"), placeAt(folder.path() / "b"));
    }));
    CHECK_FALSE(fs::exists(folder.path() / "b"));
}

TEST_CASE("another disk is not reached by moving") {
    const TemporaryFolder folder;
    writeFile(folder.path() / "a", "content");
    char pattern[] = "/dev/shm/disksense64-test-XXXXXX";
    REQUIRE(mkdtemp(pattern) != nullptr);
    CHECK(platform::move_without_replacing(placeAt(folder.path() / "a"), placeAt(fs::path(pattern) / "a")) ==
          std::errc::cross_device_link);
    CHECK(platform::add_name(placeAt(folder.path() / "a"), placeAt(fs::path(pattern) / "a")) ==
          std::errc::cross_device_link);
    CHECK(readFile(folder.path() / "a") == "content");
    CHECK(rmdir(pattern) == 0);
}

TEST_CASE("it knows beforehand if a name cannot be taken away") {
    const TemporaryFolder folder;
    writeFile(folder.path() / "a", "content");
    CHECK_FALSE(platform::check_can_remove(placeAt(folder.path() / "a")));
    // Not even the administrator can change this folder
    CHECK(platform::check_can_remove(placeAt("/proc/self/status")));
}

TEST_CASE("only the person can enter in a private folder or read a locked file") {
    const TemporaryFolder folder;
    const mode_t before = umask(0);
    const std::error_code created = platform::create_private_folder(folder.path() / "one/two");
    platform::LockedFile file;
    const std::error_code locked = platform::LockedFile::create(folder.path() / "journal", file);
    umask(before);
    CHECK_FALSE(created);
    CHECK_FALSE(locked);
    CHECK((systemStatus(folder.path() / "one").st_mode & 07777) == 0700);
    CHECK((systemStatus(folder.path() / "one/two").st_mode & 07777) == 0700);
    CHECK((systemStatus(folder.path() / "journal").st_mode & 07777) == 0600);
}

TEST_CASE("the lock of a file ends with the process that had it, however it ends") {
    const TemporaryFolder folder;
    const fs::path path = folder.path() / "journal";
    const pid_t child = fork();
    REQUIRE(child >= 0);
    if (child == 0) {
        platform::LockedFile file;
        const bool ready = !platform::LockedFile::create(path, file) && !file.append("half a li");
        raise(ready ? SIGKILL : SIGTERM);
    }
    int status = 0;
    REQUIRE(waitpid(child, &status, 0) == child);
    REQUIRE(WTERMSIG(status) == SIGKILL);
    platform::LockedFile file;
    CHECK_FALSE(platform::LockedFile::open(path, file));
    CHECK(readFile(path) == "half a li");
}
