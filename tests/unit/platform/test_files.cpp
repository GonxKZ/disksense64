#include <doctest/doctest.h>

#include "platform/util/files.h"
#include "tests/support/test_support.h"

namespace fs = std::filesystem;
using platform::FileKind;
using platform::FileStatus;
using platform::Place;
using test_support::readFile;
using test_support::readTree;
using test_support::TemporaryFolder;
using test_support::writeFile;

static Place placeAt(const fs::path& path) {
    Place place;
    REQUIRE_FALSE(Place::open(path, place));
    return place;
}

static FileStatus statusOf(const fs::path& path) {
    FileStatus status;
    REQUIRE_FALSE(platform::look_at(path, status));
    return status;
}

TEST_CASE("the identity changes with the content and with the file, not with the name") {
    const TemporaryFolder folder;
    const fs::path file = folder.path() / "a.txt";
    writeFile(file, "one");
    const FileStatus before = statusOf(file);
    CHECK(before.kind == FileKind::file);
    CHECK(before.identity.size == 3);
    CHECK(before.names == 1);

    fs::rename(file, folder.path() / "b.txt");
    CHECK(statusOf(folder.path() / "b.txt").identity == before.identity);

    writeFile(file, "one");
    CHECK(statusOf(file).identity.file != before.identity.file);
    fs::last_write_time(folder.path() / "b.txt", fs::file_time_type::clock::now() - std::chrono::hours(1));
    CHECK(statusOf(folder.path() / "b.txt").identity != before.identity);
}

TEST_CASE("looking at something that is not there says so") {
    const TemporaryFolder folder;
    FileStatus status;
    CHECK(platform::look_at(folder.path() / "nothing", status) == std::errc::no_such_file_or_directory);
    CHECK(platform::look_at(folder.path() / "nothing/at/all", status) == std::errc::no_such_file_or_directory);
    CHECK(platform::look_at("", status));
    CHECK(platform::look_at(folder.path() / "..", status) == std::errc::invalid_argument);
}

TEST_CASE("a file is moved only to a free place") {
    const TemporaryFolder folder;
    writeFile(folder.path() / "from.txt", "mine");
    fs::create_directory(folder.path() / "other");
    CHECK_FALSE(
        platform::move_without_replacing(placeAt(folder.path() / "from.txt"), placeAt(folder.path() / "other/to.txt")));
    CHECK(readFile(folder.path() / "other/to.txt") == "mine");
    CHECK_FALSE(fs::exists(folder.path() / "from.txt"));

    writeFile(folder.path() / "taken.txt", "theirs");
    const auto before = readTree(folder.path());
    CHECK(platform::move_without_replacing(placeAt(folder.path() / "other/to.txt"),
                                           placeAt(folder.path() / "taken.txt")) == std::errc::file_exists);
    CHECK(platform::move_without_replacing(placeAt(folder.path() / "other"), placeAt(folder.path() / "taken.txt")) ==
          std::errc::file_exists);
    CHECK(platform::move_without_replacing(placeAt(folder.path() / "taken.txt"), placeAt(folder.path() / "other")) ==
          std::errc::file_exists);
    CHECK(readTree(folder.path()) == before);
}

TEST_CASE("two files exchange their places, and nothing is left behind") {
    const TemporaryFolder folder;
    writeFile(folder.path() / "aside", "new");
    writeFile(folder.path() / "file.txt", "old");
    CHECK_FALSE(platform::exchange(placeAt(folder.path() / "aside"), placeAt(folder.path() / "file.txt")));
    CHECK(readTree(folder.path()) == std::map<std::string, std::string>{{"aside", "old"}, {"file.txt", "new"}});
}

TEST_CASE("an exchange that was cut half-way is finished or reverted, whatever is missing") {
    const TemporaryFolder folder;
    const Place aside = placeAt(folder.path() / "aside");
    const Place file = placeAt(folder.path() / "file.txt");
    std::map<std::string, std::string> expected;

    SUBCASE("before putting the new one in its place") {
        writeFile(folder.path() / "aside", "new");
        writeFile(folder.path() / "aside.old", "old");
        expected = {{"aside", "new"}, {"file.txt", "old"}};
    }
    SUBCASE("after putting it") {
        writeFile(folder.path() / "file.txt", "new");
        writeFile(folder.path() / "aside.old", "old");
        expected = {{"aside", "old"}, {"file.txt", "new"}};
    }
    SUBCASE("there was nothing half-way") {
        writeFile(folder.path() / "file.txt", "old");
        expected = {{"file.txt", "old"}};
    }
    CHECK_FALSE(platform::mend_exchange(aside, file));
    CHECK(readTree(folder.path()) == expected);
}

TEST_CASE("an exchange that cannot be mended does not replace what somebody else has put there") {
    const TemporaryFolder folder;
    writeFile(folder.path() / "aside", "new");
    writeFile(folder.path() / "aside.old", "old");
    writeFile(folder.path() / "file.txt", "from somebody else");
    const auto before = readTree(folder.path());
    CHECK(platform::mend_exchange(placeAt(folder.path() / "aside"), placeAt(folder.path() / "file.txt")) ==
          std::errc::file_exists);
    CHECK(readTree(folder.path()) == before);
}

TEST_CASE("a file can have two names, but not one that is taken") {
    const TemporaryFolder folder;
    writeFile(folder.path() / "a", "content");
    writeFile(folder.path() / "taken", "theirs");
    CHECK_FALSE(platform::add_name(placeAt(folder.path() / "a"), placeAt(folder.path() / "b")));
    CHECK(statusOf(folder.path() / "b").identity == statusOf(folder.path() / "a").identity);
    CHECK(statusOf(folder.path() / "a").names == 2);
    CHECK(platform::add_name(placeAt(folder.path() / "a"), placeAt(folder.path() / "taken")) == std::errc::file_exists);
    CHECK(readFile(folder.path() / "taken") == "theirs");
}

TEST_CASE("removing a folder needs it to be empty") {
    const TemporaryFolder folder;
    writeFile(folder.path() / "full/a", "content");
    fs::create_directory(folder.path() / "empty");
    CHECK(platform::remove_name(placeAt(folder.path() / "full")) == std::errc::directory_not_empty);
    CHECK_FALSE(platform::remove_name(placeAt(folder.path() / "empty")));
    CHECK_FALSE(platform::remove_name(placeAt(folder.path() / "full/a")));
    CHECK(readTree(folder.path()) == std::map<std::string, std::string>{{"full", "(folder)"}});
}

TEST_CASE("a copy has the same content and date, and does not replace anything") {
    const TemporaryFolder folder;
    std::string content;
    for (int i = 0; i < 300'000; ++i)
        content += static_cast<char>(i * 7 % 251);
    for (const std::string& each : {std::string(), std::string("short"), content}) {
        CAPTURE(each.size());
        writeFile(folder.path() / "a", each);
        fs::last_write_time(folder.path() / "a", fs::file_time_type::clock::now() - std::chrono::hours(48));
        CHECK_FALSE(platform::copy_to(placeAt(folder.path() / "a"), placeAt(folder.path() / "b")));
        CHECK(readFile(folder.path() / "b") == each);
        CHECK(statusOf(folder.path() / "b").identity.modified == statusOf(folder.path() / "a").identity.modified);
        bool same = false;
        CHECK_FALSE(platform::compare(placeAt(folder.path() / "a"), placeAt(folder.path() / "b"), same));
        CHECK(same);
        CHECK(platform::copy_to(placeAt(folder.path() / "a"), placeAt(folder.path() / "b")) == std::errc::file_exists);
        fs::remove(folder.path() / "b");
    }
}

TEST_CASE("two files are the same only if every byte is") {
    const TemporaryFolder folder;
    const std::string content(200'000, 'a');
    writeFile(folder.path() / "a", content);
    const auto sameAs = [&](std::string other) {
        writeFile(folder.path() / "b", other);
        bool same = true;
        CHECK_FALSE(platform::compare(placeAt(folder.path() / "a"), placeAt(folder.path() / "b"), same));
        return same;
    };
    CHECK(sameAs(content));
    for (const std::size_t position : {std::size_t{0}, content.size() / 2, content.size() - 1}) {
        std::string other = content;
        other[position] = 'b';
        CHECK_FALSE(sameAs(other));
    }
    CHECK_FALSE(sameAs(content + "a"));
    CHECK_FALSE(sameAs(content.substr(1)));
    CHECK_FALSE(sameAs(""));
}

TEST_CASE("a mark goes before the extension, and the name still fits") {
    using platform::marked_name;
    CHECK(marked_name("photo.jpg", ".2", 0) == fs::path("photo.2.jpg"));
    CHECK(marked_name("photo", ".2", 0) == fs::path("photo.2"));
    CHECK(marked_name(".profile", ".2", 0) == fs::path(".profile.2"));
    CHECK(marked_name("photo.jpg", "", 0) == fs::path("photo.jpg"));
    const std::string longName(251, 'x');
    CHECK(marked_name(longName + ".jpg", ".2", 10).string() == std::string(239, 'x') + ".2.jpg");
    CHECK(marked_name(longName, "", 10).string() == std::string(245, 'x'));
    // An extension that long is not one
    CHECK(marked_name("a." + std::string(250, 'x'), ".2", 10).string() == "a." + std::string(241, 'x') + ".2");
}

TEST_CASE("a random mark does not come out twice") {
    const std::string mark = platform::random_mark();
    CHECK(mark.size() == 16);
    CHECK(mark.find_first_not_of("0123456789abcdef") == std::string::npos);
    CHECK(mark != platform::random_mark());
}

TEST_CASE("only one can have a locked file, and the next one goes on where it was left") {
    const TemporaryFolder folder;
    const fs::path path = folder.path() / "journal";
    {
        platform::LockedFile file;
        REQUIRE_FALSE(platform::LockedFile::create(path, file));
        CHECK_FALSE(file.append("one\n"));
        CHECK_FALSE(file.sync());
        platform::LockedFile other;
        CHECK(platform::LockedFile::open(path, other) == std::errc::device_or_resource_busy);
        CHECK(platform::LockedFile::create(path, other) == std::errc::file_exists);
        CHECK(platform::LockedFile::in_use(path));
        CHECK(readFile(path) == "one\n");
    }
    CHECK_FALSE(platform::LockedFile::in_use(path));
    platform::LockedFile file;
    REQUIRE_FALSE(platform::LockedFile::open(path, file));
    CHECK_FALSE(file.append("two\n"));
    CHECK(readFile(path) == "one\ntwo\n");
    CHECK(platform::LockedFile::open(folder.path() / "nothing", file) == std::errc::no_such_file_or_directory);
}

TEST_CASE("a private folder is created with those on the way to it, and it can exist") {
    const TemporaryFolder folder;
    CHECK_FALSE(platform::create_private_folder(folder.path() / "one/two/three"));
    CHECK(fs::is_directory(folder.path() / "one/two/three"));
    CHECK_FALSE(platform::create_private_folder(folder.path() / "one/two/three"));
    writeFile(folder.path() / "file", "");
    CHECK(platform::create_private_folder(folder.path() / "file"));
    CHECK(platform::create_private_folder("relative") == std::errc::invalid_argument);
}

TEST_CASE("the folders that a file needs are removed again if nobody uses them") {
    const TemporaryFolder folder;
    fs::create_directories(folder.path() / "there");
    const std::vector<fs::path> missing = platform::missing_folders(folder.path() / "there/one/two/a.txt");
    CHECK(missing == std::vector<fs::path>{folder.path() / "there/one", folder.path() / "there/one/two"});
    CHECK(platform::missing_folders("not-there/a.txt") == std::vector<fs::path>{"not-there"});
    CHECK(platform::missing_folders("a.txt").empty());

    fs::create_directories(missing.back());
    writeFile(folder.path() / "there/one/mine", "x");
    platform::remove_empty_folders(missing);
    CHECK(readTree(folder.path()) == std::map<std::string, std::string>{
                                         {"there", "(folder)"}, {"there/one", "(folder)"}, {"there/one/mine", "x"}});
}
