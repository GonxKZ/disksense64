#include <doctest/doctest.h>

#include <sstream>

#include "apps/DiskSense.Cli/program.h"
#include "tests/cli/support/cli.h"

#ifndef _WIN32
#include <unistd.h>
#endif

namespace fs = std::filesystem;
using test_support::check;
using test_support::Playground;
using test_support::runCli;

TEST_CASE("it counts the files and adds up their sizes") {
    const Playground folder;
    check({
        {{"scan", "b"}, 0, "Processed 1 files (2 bytes)", ""},
        {{"scan", "./a/sub/../sub/"}, 0, "Processed 1 files (2 bytes)", ""},
        {{"scan", fs::absolute("b").string()}, 0, "Processed 1 files (2 bytes)", ""},
    });
}

TEST_CASE("a folder that it cannot read is an error") {
    const Playground folder;
    check({
        {{"scan", "/not/there"}, 1, "", "/not/there cannot be read"},
        {{"scan", "a/one.bin"}, 1, "", "a/one.bin cannot be read"},
        {{"scan", "/not/there", "--json"}, 1, "", "/not/there cannot be read"},
        {{"scan", "/not/there", "--quiet"}, 1, "", "/not/there cannot be read"},
    });
}

TEST_CASE("wrong arguments are an error that names them") {
    const Playground folder;
    check({
        {{"scan"}, 2, "", "folder is required"},
        {{"scan", ""}, 2, "", "empty argument"},
        {{"scan", "a", "--made-up"}, 2, "", "--made-up"},
        {{"scan", "--made-up", "a"}, 2, "", "--made-up"},
        {{"scan", "a", "--made-up=1"}, 2, "", "--made-up=1"},
        {{"scan", "a", "-x"}, 2, "", "-x"},
        {{"scan", "a", "b"}, 2, "", "not expected: b"},
        {{"scan", "a", "--JSON"}, 2, "", "--JSON"},
        {{"scan", "a", "--js"}, 2, "", "--js"},
        {{"scan", "a", "--json=no"}, 2, "", "--json: \"no\" is not expected"},
        {{"scan", "a", "--json="}, 2, "", "--json= has no value"},
        {{"scan", "a", "--made\033[2Jup"}, 2, "", "--made?[2Jup"},
    });
}

TEST_CASE("--json writes one document, and the messages go to the error output") {
    const Playground folder;

    const auto result = runCli({"scan", "b", "--json"});

    CHECK(result.exitCode == 0);
    const std::string expected = "{\n  \"folder\": \"" + fs::canonical("b").string() + "\",\n" +
                                 "  \"files\": 1,\n  \"bytes\": 2,\n  \"milliseconds\": ";
    CHECK(result.output.substr(0, expected.size()) == expected);
    CHECK(result.errors == doctest::Contains("Scan completed!"));

#ifdef PYTHON
    const auto python = test_support::runShell(std::string("'" DISKSENSE_CLI "' scan b --json 2>/dev/null | '") + PYTHON
                                               "' -I -m json.tool");
    CHECK(python.exitCode == 0);
    CHECK(python.output == doctest::Contains("\"files\": 1"));
#endif
}

TEST_CASE("--quiet says nothing when all goes well") {
    const Playground folder;
    check({{{"scan", "b", "--quiet"}, 0, "", ""}});

    const auto result = runCli({"--quiet", "scan", "b"});
    CHECK(result.exitCode == 2);

    CHECK(runCli({"scan", "--json", "--quiet", "b"}).errors == "");
}

TEST_CASE("the progress is for whoever is looking at it, and is gone at the end") {
    const Playground folder;
    for (int i = 0; i < 1000; ++i)
        test_support::writeFile("many/" + std::to_string(i), "");
    const auto errorsOf = [](const std::vector<std::string>& arguments, bool attended) {
        const test_support::TemporaryFolder data;
        const auto openIndex = [&] { return std::make_unique<LSMIndex>(data.path().string()); };
        std::ostringstream out;
        std::ostringstream err;
        CHECK(cli::run(arguments, {out, err, attended, openIndex}) == cli::ExitCode::Done);
        return err.str();
    };

    const std::string line = "Processed 1000 files...";
    CHECK(errorsOf({"scan", "many"}, true) == line + '\r' + std::string(line.size(), ' ') + '\r');
    CHECK(errorsOf({"scan", "many", "--quiet"}, true) == "");
    CHECK(errorsOf({"scan", "many"}, false) == "");
    CHECK(runCli({"scan", "many"}).errors == ""); // here the errors go to a file
}

TEST_CASE("scanning ends however big the files are") {
    // The first index locked itself after 64 MiB of files
    const Playground folder;
    for (const char* name : {"one.bin", "two.bin", "three.bin"}) {
        test_support::writeFile(fs::path("big") / name, "x");
        fs::resize_file(fs::path("big") / name, 40 * 1024 * 1024);
    }

    const auto result = runCli({"scan", "big"});

    CHECK(result.exitCode == 0);
    CHECK(result.output == doctest::Contains("Processed 3 files (125829120 bytes)"));
    CHECK(result.errors == "");
}

TEST_CASE("without a home it does not write in the folder that it scans") {
    const Playground folder;
    test_support::unsetVariable("HOME"); // without XDG_DATA_HOME too, the program would ask the system for the real one
    check({{{"scan", "b"}, 0, "Processed 1 files", ""}});
}

#ifndef _WIN32 // which does not have these names, permissions or files
TEST_CASE("the folder can have any name") {
    // Each one has a file of a different size, and next to some of them there is the folder that a mistake would read
    const Playground folder;
    const std::vector<std::string> names = {"[[aa]]",  "[a]",  "[[]]",  "[]",         "[a,b]", "{}",    "--help",
                                            "--json",  "a\\b", "-5",    "++",         "a b",   "ñandú", "\"",
                                            "caf\xE9", "a\nb", "$HOME", "--x=[[aa]]", "--x=",  "-"};
    for (size_t i = 0; i < names.size(); ++i)
        test_support::writeFile(fs::path("names/" + names[i]) / "file", std::string(100 + i, 'x'));
    fs::current_path("names");
    for (size_t i = 0; i < names.size(); ++i)
        check({{{"scan", "--", names[i]}, 0, "Processed 1 files (" + std::to_string(100 + i) + " bytes)", ""}});
    for (const char* name : {"[[aa]]", "[a]", "[[]]", "{}", "a\\b", "++", "a b", "$HOME"})
        check({{{"scan", name}, 0, "Processed 1 files", ""}});
}

TEST_CASE("a folder without permission is an error") {
    if (geteuid() == 0) {
        MESSAGE("not tried: root can read every folder");
        return;
    }
    const Playground folder;
    fs::create_directory("closed");
    fs::permissions("closed", fs::perms::none);

    const auto result = runCli({"scan", "closed"});

    fs::permissions("closed", fs::perms::owner_all);
    CHECK(result.exitCode == 1);
    CHECK(result.output == "");
    CHECK(result.errors == doctest::Contains("closed cannot be read: Permission denied"));
}

TEST_CASE("an output that cannot be written is an error") {
    const Playground folder;
    for (const char* option : {"", "--json"}) {
        CAPTURE(option);
        const auto result =
            test_support::runShell(std::string("'" DISKSENSE_CLI "' scan b ") + option + " > /dev/full");
        CHECK(result.exitCode == 1);
        CHECK(result.errors == doctest::Contains("could not be written"));
    }
}

TEST_CASE("the name in a warning cannot give orders to the terminal") {
    if (geteuid() == 0) {
        MESSAGE("not tried: root can read every folder");
        return;
    }
    const test_support::TemporaryFolder folder;
    const fs::path closed = folder.path() / "a\033[2Jb";
    fs::create_directory(closed);
    fs::permissions(closed, fs::perms::none);

    const auto result = runCli({"scan", folder.path().string()});

    fs::permissions(closed, fs::perms::owner_all);
    CHECK(result.errors == doctest::Contains("/a?[2Jb"));
    CHECK_FALSE(result.errors == doctest::Contains("\033"));
}
#endif
