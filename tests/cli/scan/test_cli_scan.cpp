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

TEST_CASE("without a home it does not write in the folder that it scans") {
    test_support::TemporaryFolder folder;
    test_support::writeFile(folder.path() / "notes.txt", "mine");
    const auto before = test_support::readTree(folder.path());
    test_support::unsetVariable("HOME");

    const auto result = runCli({"scan", folder.path().string()});

    CHECK(result.exitCode == 0);
    CHECK(test_support::readTree(folder.path()) == before);
}

#ifndef _WIN32 // which does not allow this name
TEST_CASE("the name in a warning cannot give orders to the terminal") {
    // A link to itself cannot be opened
    test_support::TemporaryFolder folder;
    const std::string name = "a\033[2Jb";
    std::filesystem::create_symlink(name, folder.path() / name);

    const auto result = runCli({"scan", folder.path().string()});

    CHECK(result.errors == doctest::Contains("/a?[2Jb"));
    CHECK_FALSE(result.errors == doctest::Contains("\033"));
}
#endif
