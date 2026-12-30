#include <doctest/doctest.h>

#include <sstream>

#include "apps/DiskSense.Cli/program.h"
#include "tests/cli/support/cli.h"

using test_support::check;
using test_support::CliResult;
using test_support::Playground;
using test_support::runCli;

// The program with the command of this test, which the real one does not have
static CliResult runHere(const std::vector<std::string>& arguments) {
    std::ostringstream out;
    std::ostringstream err;
    const cli::ExitCode code = cli::run(arguments, {out, err, false, {}});
    return {static_cast<int>(code), out.str(), err.str()};
}

TEST_CASE("the help says which commands there are and what their exit codes mean") {
    const auto help = runCli({});
    CHECK(help.exitCode == 0);
    CHECK(help.errors == "");
    for (const char* text : {"\n  cleanup ", "\n  dedupe ", "\n  export ", "\n  scan ", "\n  secure-delete ", "\n  0  ",
                             "\n  1  ", "\n  2  ", "\n  3  ", "Usage: DiskSense.Cli <command> [options]"})
        CHECK(help.output == doctest::Contains(text));
    // These two never did anything
    CHECK(help.output != doctest::Contains("similar"));
    CHECK(help.output != doctest::Contains("treemap"));

    for (const char* argument : {"--help", "-h", "help"})
        CHECK(runCli({argument}).output == help.output);
}

TEST_CASE("each command explains its options") {
    const Playground folder;
    check({
        {{"scan", "--help"}, 0, "Usage: DiskSense.Cli scan <folder> [options]\n", ""},
        {{"scan", "-h"}, 0, "Usage: DiskSense.Cli scan <folder> [options]\n", ""},
        {{"help", "scan"}, 0, "Usage: DiskSense.Cli scan <folder> [options]\n", ""},
        {{"scan", "a", "--help"}, 0, "Usage: DiskSense.Cli scan <folder> [options]\n", ""},
        {{"cleanup", "--help"}, 0, "Usage: DiskSense.Cli cleanup [<folder>] [options]\n", ""},
        {{"cleanup", "--help"}, 0, "\n  --undo-quarantine=<folder>  Off", ""},
        {{"cleanup", "--help"}, 0, "\n  --quarantine[=<folder>]     Off", ""},
        {{"dedupe", "--help"}, 0, "\n  --action=simulate|hardlink|move|delete\n", ""},
        {{"dedupe", "--help"}, 0, "[default: 1024]\n", ""},
        {{"export", "--help"}, 0, "Usage: DiskSense.Cli export <format> <file> [options]\n", ""},
        {{"secure-delete", "--help"}, 0, "\n  --passes=<times>", ""},
    });
}

TEST_CASE("a command that does not exist is an error that names it") {
    const Playground folder;
    for (const char* name :
         {"escanear", "inventada", "similar", "treemap", "Scan", "--made-up", "--json", "-", "s\033[2Jcan"}) {
        std::string shown = name;
        if (const size_t escape = shown.find('\033'); escape != std::string::npos)
            shown[escape] = '?';
        check({{{name, "a"}, 2, "", "There is no command \"" + shown + "\""}});
    }
    check({
        {{""}, 2, "", "There is no command \"\""},
        {{"help", "escanear"}, 2, "", "There is no command \"escanear\""},
    });
}

TEST_CASE("a file with a command is all that the program needs to have it") {
    CHECK(runHere({}).output == doctest::Contains("\n  made-up        Repeat a word\n"));
    CHECK(runHere({}).output == doctest::Contains("\n  DiskSense.Cli made-up word\n"));
    CHECK(runHere({"made-up", "--help"}).output == doctest::Contains("Examples:\n  DiskSense.Cli made-up word\n"));

    const auto done = runHere({"made-up", "word"});
    CHECK(done.exitCode == 3);
    CHECK(done.output == "word word\n");
    CHECK(done.errors == "");

    const auto failed = runHere({"made-up", "fail"});
    CHECK(failed.exitCode == 1);
    CHECK(failed.output == "");
    CHECK(failed.errors == "The word is fail\n");

    CHECK(runCli({"made-up", "word"}).exitCode == 2);
}

TEST_CASE("a mistake says how to see the help of that command") {
    CHECK(runCli({"scan"}).errors ==
          "scan: folder is required. Run \"DiskSense.Cli scan --help\" to see how to use it\n");
}
