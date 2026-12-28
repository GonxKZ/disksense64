#include <doctest/doctest.h>

#include "core/cleanup/cleanup.h"
#include "tests/cli/support/cli.h"
#include "tests/support/test_support.h"

namespace fs = std::filesystem;
using test_support::runCli;

TEST_CASE("it lists what is left over and does not touch it") {
    test_support::TemporaryFolder folder;
    test_support::writeFile(folder.path() / "old.log", "mine");
    fs::create_directory(folder.path() / "empty");
    const auto before = test_support::readTree(folder.path());

    const auto result = runCli({"cleanup", folder.path().string()});

    CHECK(result.exitCode == 0);
    CHECK(result.output == doctest::Contains("old.log"));
    CHECK(result.output == doctest::Contains("empty"));
    CHECK(test_support::readTree(folder.path()) == before);
}

#ifndef _WIN32 // which does not allow these names
TEST_CASE("the name of a file cannot give orders to the terminal or look like another file") {
    test_support::TemporaryFolder folder;
    test_support::writeFile(folder.path() / "a\033[2Jb.tmp", "ESC [ 2 J clears the screen");
    test_support::writeFile(folder.path() / "c\n[FILE] made-up.tmp", "two lines");
    test_support::writeFile(folder.path() / "ñandú.tmp", "nothing odd");

    const auto result = runCli({"cleanup", folder.path().string()});

    CHECK(result.output == doctest::Contains("/a?[2Jb.tmp"));
    CHECK(result.output == doctest::Contains("/c?[FILE] made-up.tmp"));
    CHECK(result.output == doctest::Contains("/ñandú.tmp"));
    CHECK_FALSE(result.output == doctest::Contains("\033"));
}
#endif

TEST_CASE("days that are not a number are an error, and do not list every file") {
    test_support::TemporaryFolder folder;
    test_support::writeFile(folder.path() / "today.log", "mine");

    const auto result = runCli({"cleanup", folder.path().string(), "--older-than=month"});

    CHECK(result.exitCode == 1);
    CHECK(result.errors == doctest::Contains("--older-than=month"));
    CHECK_FALSE(result.output == doctest::Contains("today.log"));
}

TEST_CASE("taking it away is off, even with permission to delete") {
    test_support::setVariable("DISKSENSE_ALLOW_DELETE", "1");
    test_support::TemporaryFolder folder;
    test_support::writeFile(folder.path() / "old.log", "mine");
    fs::create_directory(folder.path() / "empty");
    const auto before = test_support::readTree(folder.path());

    for (const auto& quarantine : {std::string("--quarantine"), "--quarantine=" + (folder.path() / "q").string()}) {
        CAPTURE(quarantine);
        const auto result = runCli({"cleanup", folder.path().string(), quarantine, "--simulate=0"});

        CHECK(result.exitCode == 1);
        CHECK(result.errors == doctest::Contains("off in this version"));
        CHECK(result.errors == doctest::Contains("docs/guia/limpieza.md"));
        CHECK(test_support::readTree(folder.path()) == before);
    }
}

TEST_CASE("undoing is off and does not replace the file that is now in that place") {
    test_support::TemporaryFolder folder;
    test_support::writeFile(folder.path() / "notes.log", "old");
    CleanupOptions options;
    options.simulateOnly = false;
    options.useQuarantine = true;
    options.quarantineDir = (folder.path() / "quarantine").string();
    REQUIRE(cleanup_apply(cleanup_analyze(folder.path().string(), options), options) == 1);
    test_support::writeFile(folder.path() / "notes.log", "new");
    const auto before = test_support::readTree(folder.path());
    const std::string undo = "--undo-quarantine=" + options.quarantineDir;

    for (const auto& arguments : {std::vector<std::string>{"cleanup", folder.path().string(), undo},
                                  std::vector<std::string>{"cleanup", undo}}) {
        CAPTURE(arguments.size());
        const auto result = runCli(arguments);

        CHECK(result.exitCode == 1);
        CHECK(result.errors == doctest::Contains("off in this version"));
        CHECK(result.errors == doctest::Contains("docs/guia/limpieza.md"));
        CHECK(test_support::readTree(folder.path()) == before);
    }
}
