#include <doctest/doctest.h>

#include "core/report/output_file.h"
#include "tests/support/test_support.h"

#ifndef _WIN32
#include <sys/stat.h>
#endif

namespace fs = std::filesystem;
using report::OutputFile;
using test_support::readTree;

using Tree = std::map<std::string, std::string>;

TEST_CASE("the file appears whole at the end, in place of the one that there was") {
    const test_support::TemporaryFolder folder;
    const fs::path destination = folder.path() / "list.csv";
    test_support::writeFile(destination, "yesterday");

    OutputFile file(destination);
    file.stream() << "today" << std::flush;
    CHECK(test_support::readFile(destination) == "yesterday");

    CHECK_FALSE(file.commit());
    CHECK(readTree(folder.path()) == Tree{{"list.csv", "today"}});
}

TEST_CASE("without commit() nothing changes and nothing is left behind") {
    const test_support::TemporaryFolder folder;
    test_support::writeFile(folder.path() / "list.csv", "yesterday");
    {
        OutputFile file(folder.path() / "list.csv");
        file.stream() << "half" << std::flush;
    }
    CHECK(readTree(folder.path()) == Tree{{"list.csv", "yesterday"}});
}

TEST_CASE("the error says why it could not write") {
    const test_support::TemporaryFolder folder;
    const Tree before = readTree(fs::current_path());

    for (const fs::path& destination : {folder.path() / "missing" / "list.csv", fs::path()}) {
        CAPTURE(destination);
        OutputFile file(destination);
        file.stream() << "text";
        CHECK(file.commit() == std::errc::no_such_file_or_directory);
    }
    CHECK(readTree(fs::current_path()) == before);
    CHECK(readTree(folder.path()).empty());
}

#ifndef _WIN32
TEST_CASE("a folder is not a place to write") {
    const test_support::TemporaryFolder folder;
    OutputFile file(folder.path());
    file.stream() << "text";
    CHECK(file.commit() == std::errc::is_a_directory);
}

TEST_CASE("a full disk is an error, also when it fills up with the last bytes") {
    for (const size_t size : {size_t(1), size_t(1) << 20}) {
        CAPTURE(size);
        OutputFile file("/dev/full");
        file.stream() << std::string(size, 'x');
        CHECK(file.commit() == std::errc::no_space_on_device);
        CHECK(fs::is_character_file("/dev/full"));
    }
}

TEST_CASE("it writes to the file that a link points to, and keeps its permissions") {
    const test_support::TemporaryFolder folder;
    test_support::writeFile(folder.path() / "real" / "list.csv", "yesterday");
    fs::permissions(folder.path() / "real" / "list.csv", fs::perms::owner_read | fs::perms::owner_write);
    fs::create_symlink(folder.path() / "real" / "list.csv", folder.path() / "link.csv");

    OutputFile file(folder.path() / "link.csv");
    file.stream() << "today";
    CHECK_FALSE(file.commit());

    CHECK(fs::is_symlink(folder.path() / "link.csv"));
    CHECK(test_support::readFile(folder.path() / "real" / "list.csv") == "today");
    CHECK(fs::status(folder.path() / "real" / "list.csv").permissions() ==
          (fs::perms::owner_read | fs::perms::owner_write));
}

TEST_CASE("a new file gets the permissions that the person gives to any other") {
    const test_support::TemporaryFolder folder;
    const mode_t before = umask(0027);
    OutputFile file(folder.path() / "list.csv");
    CHECK_FALSE(file.commit());
    umask(before);
    CHECK(fs::status(folder.path() / "list.csv").permissions() ==
          (fs::perms::owner_read | fs::perms::owner_write | fs::perms::group_read));
}
#endif
