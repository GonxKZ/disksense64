// The tests move files to the trash and write settings. This checks that they cannot do it in a real home.
#include <doctest/doctest.h>

#include <cstdlib>
#include <filesystem>
#include <string>

namespace fs = std::filesystem;

TEST_CASE("every personal folder belongs to the test and starts empty") {
    for (const char* name : {"HOME", "TMPDIR", "XDG_DATA_HOME", "XDG_CONFIG_HOME", "XDG_CACHE_HOME", "XDG_STATE_HOME",
                             "XDG_RUNTIME_DIR"}) {
        CAPTURE(name);
        const char* value = std::getenv(name);
        REQUIRE(value != nullptr);
        CHECK(fs::path(value).parent_path() == fs::path(SANDBOX));
        CHECK(fs::is_directory(value));
        CHECK(fs::is_empty(value));
    }
}

TEST_CASE("deleting is not allowed unless the test asks for it") {
    CHECK(std::getenv("DISKSENSE_ALLOW_DELETE") == nullptr);
}
