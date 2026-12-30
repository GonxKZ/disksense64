#include <doctest/doctest.h>

#include <chrono>

#include "core/cleanup/cleanup.h"
#include "tests/cli/support/cli.h"

namespace fs = std::filesystem;
using test_support::check;
using test_support::Playground;
using test_support::runCli;

static const char nothingDone[] = "Simulation only. No changes were made.";

TEST_CASE("it lists what is left over and does not touch it") {
    const Playground folder;
    fs::create_directory("a/empty");
    check({
        {{"cleanup", "a"}, 0, "Residue candidates: 3\nTotal potential cleanup: 4 bytes\n", ""},
        {{"cleanup", "a"}, 0, "[FILE] a/old.tmp (2)\n", ""},
        {{"cleanup", "a"}, 0, "[FILE] a/sub/today.log (2)\n", ""},
        {{"cleanup", "a"}, 0, "[DIR]  a/empty (0)\n", ""},
        {{"cleanup", "a"}, 0, nothingDone, ""},
        {{"cleanup", "b"}, 0, "Residue candidates: 0\n", ""},
    });
}

TEST_CASE("--quiet leaves only the list, and --json writes it as a document") {
    const Playground folder;
    fs::create_directory("a/empty");

    CHECK(runCli({"cleanup", "a", "--extensions=.tmp", "--quiet"}).output ==
          "Residue candidates: 2\nTotal potential cleanup: 2 bytes\n[FILE] a/old.tmp (2)\n[DIR]  a/empty (0)\n");

    const auto result = runCli({"cleanup", "a", "--extensions=.tmp", "--json"});
    CHECK(result.exitCode == 0);
    CHECK(result.output == R"({
  "folder": "a",
  "simulated": true,
  "bytes": 2,
  "candidates": [
    {"path": "a/old.tmp", "type": "file", "size": 2},
    {"path": "a/empty", "type": "folder", "size": 0}
  ]
}
)");
    CHECK(result.errors == std::string(nothingDone) + '\n');
}

TEST_CASE("the options choose which files it lists") {
    const Playground folder;
    fs::create_directory("a/empty");
    test_support::writeFile("a/notes.BAK", "x");
    fs::last_write_time("a/old.tmp", fs::file_time_type::clock::now() - std::chrono::hours(24 * 40));
    check({
        {{"cleanup", "a", "--extensions=.tmp,.log"}, 0, "Residue candidates: 3\n", ""},
        {{"cleanup", "a", "--extensions=tmp,LOG"}, 0, "Residue candidates: 3\n", ""},
        {{"cleanup", "--extensions", ".bak", "a"}, 0, "[FILE] a/notes.BAK (1)\n", ""},
        {{"cleanup", "a", "--remove-empty-dirs=0"}, 0, "Residue candidates: 2\n", ""},
        {{"cleanup", "a", "--remove-empty-dirs=false"}, 0, "Residue candidates: 2\n", ""},
        {{"cleanup", "a", "--remove-empty-dirs"}, 0, "Residue candidates: 3\n", ""},
        {{"cleanup", "a", "--older-than=30", "--remove-empty-dirs=0"}, 0, "[FILE] a/old.tmp (2)\n", ""},
        {{"cleanup", "a", "--older-than=30", "--remove-empty-dirs=0"}, 0, "Residue candidates: 1\n", ""},
        {{"cleanup", "a", "--older-than=41", "--remove-empty-dirs=0"}, 0, "Residue candidates: 0\n", ""},
        {{"cleanup", "a", "--older-than=3650", "--remove-empty-dirs=0"}, 0, "Residue candidates: 0\n", ""},
        {{"cleanup", "a", "--simulate=1"}, 0, nothingDone, ""},
        {{"cleanup", "a", "--simulate"}, 0, nothingDone, ""},
    });
}

TEST_CASE("wrong arguments are an error that names them, and it does not list anything") {
    const Playground folder;
    check({
        {{"cleanup"}, 2, "", "folder is required"},
        {{"cleanup", "--simulate=0"}, 2, "", "folder is required"},
        {{"cleanup", "a", "b"}, 2, "", "not expected: b"},
        {{"cleanup", "a", "--quarantineXYZ", "--simulate=0"}, 2, "", "--quarantineXYZ"},
        {{"cleanup", "a", "--simulate=2"}, 2, "", "--simulate: 2"},
        {{"cleanup", "a", "--simulate="}, 2, "", "--simulate= has no value"},
        {{"cleanup", "a", "--remove-empty-dirs=no"}, 2, "", "--remove-empty-dirs: no"},
        {{"cleanup", "--undo-quarantine="}, 2, "", "--undo-quarantine= has no value"},
        {{"cleanup", "--undo-quarantine"}, 2, "", "--undo-quarantine: 1 required value missing"},
        {{"cleanup", "a", "--extensions", "--json"}, 2, "", "--extensions: there is no value before --json"},
    });
    for (const char* days : {"treinta", "month", "-1", "3651", "200000", "30abc", "1e3", "3.5", "99999999999999999999"})
        check({{{"cleanup", "a", std::string("--older-than=") + days}, 2, "", std::string("--older-than: \"") + days}});
    for (const char* list : {",", ".tmp,", ".tmp,,.log", ".", "*", "*.tmp", ".tar.gz", "/", ".t/mp"})
        check({{{"cleanup", "a", std::string("--extensions=") + list}, 2, "", std::string("--extensions: \"") + list}});
}

TEST_CASE("a folder that it cannot read is an error") {
    const Playground folder;
    check({
        {{"cleanup", "/not/there", "--extensions=.tmp"}, 1, "", "/not/there cannot be read"},
        {{"cleanup", "a/old.tmp"}, 1, "", "a/old.tmp cannot be read"},
    });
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

TEST_CASE("taking it away is off, even with permission to delete") {
    test_support::setVariable("DISKSENSE_ALLOW_DELETE", "1");
    const Playground folder;
    fs::create_directory("a/empty");
    check({
        {{"cleanup", "a", "--simulate=0"}, 1, "", "cleanup --simulate=0 is off in this version"},
        {{"cleanup", "a", "--simulate=false"}, 1, "", "cleanup --simulate=0 is off in this version"},
        {{"cleanup", "a", "--quarantine", "--simulate=0"}, 1, "", "See docs/guia/limpieza.md"},
        {{"cleanup", "a", "--quarantine=q", "--simulate=0"}, 1, "", "See docs/guia/limpieza.md"},
        {{"cleanup", "--quarantine", "a"}, 1, "", "cleanup --quarantine is off in this version"},
    });
}

TEST_CASE("undoing is off and does not replace the file that is now in that place") {
    const Playground folder;
    CleanupOptions options;
    options.simulateOnly = false;
    options.useQuarantine = true;
    options.quarantineDir = "quarantine";
    options.extensions = {".tmp"};
    REQUIRE(cleanup_apply(cleanup_analyze("a", options), options) == 1);
    test_support::writeFile("a/old.tmp", "new");
    check({
        {{"cleanup", "a", "--undo-quarantine=quarantine"}, 1, "", "cleanup --undo-quarantine is off in this version"},
        {{"cleanup", "--undo-quarantine=quarantine"}, 1, "", "See docs/guia/limpieza.md"},
        {{"cleanup", "a", "--undo-quarantine=not-there"}, 1, "", "See docs/guia/limpieza.md"},
    });
}
