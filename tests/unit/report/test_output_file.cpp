#include <doctest/doctest.h>

#include "core/report/output_file.h"
#include "tests/support/test_support.h"

#ifndef _WIN32
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;
using report::OutputFile;
using test_support::readTree;

using Tree = std::map<std::string, std::string>;
using Permissions = std::map<std::string, fs::perms>;

TEST_CASE("the file appears whole at the end, in place of the one that there was") {
    const test_support::TemporaryFolder folder;
    const fs::path destination = folder.path() / "list.csv";
    test_support::writeFile(destination, "yesterday");
    fs::create_hard_link(destination, folder.path() / "another name");

    OutputFile file(destination);
    file.stream() << "today" << std::flush;
    CHECK(test_support::readFile(destination) == "yesterday");

    CHECK_FALSE(file.commit());
    // Written on top of the old one, a full disk would destroy it
    CHECK(readTree(folder.path()) == Tree{{"another name", "yesterday"}, {"list.csv", "today"}});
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

TEST_CASE("until it is whole only its owner can read it, and then it has the permissions of the previous one") {
    using enum fs::perms;
    const test_support::TemporaryFolder folder;
    const fs::path destination = folder.path() / "list.csv";
    test_support::writeFile(destination, "yesterday");
    fs::permissions(destination, owner_read | owner_write | group_read);

    const auto permissions = [&] {
        Permissions found;
        for (const auto& entry : fs::directory_iterator(folder.path()))
            found[entry.path().extension().string()] = entry.status().permissions();
        return found;
    };

    OutputFile file(destination);
    file.stream() << "today" << std::flush;
    CHECK(permissions() ==
          Permissions{{".csv", owner_read | owner_write | group_read}, {".part", owner_read | owner_write}});

    CHECK_FALSE(file.commit());
    CHECK(permissions() == Permissions{{".csv", owner_read | owner_write | group_read}});
}

TEST_CASE("a link to a file that does not exist yet stays, and the file appears where it points to") {
    const test_support::TemporaryFolder folder;
    fs::create_directory(folder.path() / "real");
    fs::create_symlink("real/list.csv", folder.path() / "one.csv");
    fs::create_symlink("one.csv", folder.path() / "two.csv");

    OutputFile file(folder.path() / "two.csv");
    file.stream() << "today";
    CHECK_FALSE(file.commit());

    CHECK(fs::is_symlink(folder.path() / "one.csv"));
    CHECK(fs::is_symlink(folder.path() / "two.csv"));
    CHECK(test_support::readFile(folder.path() / "real" / "list.csv") == "today");
}

TEST_CASE("a link that leads nowhere is an error, and stays") {
    const test_support::TemporaryFolder folder;
    fs::create_symlink("missing/list.csv", folder.path() / "lost.csv");
    fs::create_symlink("circle.csv", folder.path() / "circle.csv");

    OutputFile lost(folder.path() / "lost.csv");
    CHECK(lost.commit() == std::errc::no_such_file_or_directory);
    OutputFile circle(folder.path() / "circle.csv");
    CHECK(circle.commit() == std::errc::too_many_symbolic_link_levels);

    CHECK(fs::is_symlink(folder.path() / "lost.csv"));
    CHECK(fs::is_symlink(folder.path() / "circle.csv"));
    CHECK(std::distance(fs::directory_iterator(folder.path()), fs::directory_iterator()) == 2);
}

TEST_CASE("a file that is protected against changes stays, although its folder is not") {
    if (geteuid() == 0) {
        MESSAGE("not tried: root can change every file");
        return;
    }
    const test_support::TemporaryFolder folder;
    test_support::writeFile(folder.path() / "list.csv", "yesterday");
    fs::permissions(folder.path() / "list.csv", fs::perms::owner_read);

    OutputFile file(folder.path() / "list.csv");
    file.stream() << "today";

    CHECK(file.commit() == std::errc::permission_denied);
    CHECK(readTree(folder.path()) == Tree{{"list.csv", "yesterday"}});
}

TEST_CASE("only its owner can change a new file, and the person can take more permissions away") {
    using enum fs::perms;
    const test_support::TemporaryFolder folder;
    const auto permissionsWith = [&](mode_t mask) {
        const fs::path destination = folder.path() / std::to_string(mask);
        const mode_t before = umask(mask);
        OutputFile file(destination);
        CHECK_FALSE(file.commit());
        umask(before);
        return fs::status(destination).permissions();
    };
    CHECK(permissionsWith(0) == (owner_read | owner_write | group_read | others_read));
    CHECK(permissionsWith(0027) == (owner_read | owner_write | group_read));
}
#endif
