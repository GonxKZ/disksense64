#include <doctest/doctest.h>

#include "platform/util/trash.h"
#include "tests/support/test_support.h"

#include <algorithm>

namespace fs = std::filesystem;
using test_support::readFile;
using test_support::writeFile;

TEST_CASE("a file goes to the trash and comes back as it was") {
    test_support::TemporaryFolder folder;
    const fs::path file = folder.path() / "notes.txt";
    writeFile(file, "content");

    REQUIRE(platform::move_to_trash(file.string()));
    CHECK_FALSE(fs::exists(file));

    const auto entries = platform::list_trash();
    const auto entry = std::find_if(entries.begin(), entries.end(),
                                    [&](const auto& each) { return each.original_path == file.string(); });
    REQUIRE(entry != entries.end());
    CHECK_FALSE(entry->deletion_date.empty());

    std::string restored;
    REQUIRE(platform::restore_from_trash(*entry, &restored));
    CHECK(restored == file.string());
    CHECK(readFile(file) == "content");
}

TEST_CASE("something that does not exist cannot be sent to the trash") {
    test_support::TemporaryFolder folder;
    CHECK_FALSE(platform::move_to_trash((folder.path() / "nothing.txt").string()));
}
