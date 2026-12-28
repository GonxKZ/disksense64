#include <doctest/doctest.h>

#include "tests/cli/support/cli.h"
#include "tests/support/test_support.h"

using test_support::runCli;

TEST_CASE("scanning ends however big the files are") {
    // The first index locked itself after 64 MiB of files
    test_support::TemporaryFolder folder;
    for (const char* name : {"one.bin", "two.bin", "three.bin"}) {
        test_support::writeFile(folder.path() / name, "x");
        std::filesystem::resize_file(folder.path() / name, 40 * 1024 * 1024);
    }

    const auto result = runCli({"scan", folder.path().string()});

    CHECK(result.exitCode == 0);
    CHECK(result.output == doctest::Contains("Processed 3 files"));
    CHECK(result.errors == "");
}
