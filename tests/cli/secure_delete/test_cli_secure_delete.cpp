#include <doctest/doctest.h>

#include "tests/cli/support/cli.h"

using test_support::check;
using test_support::Playground;

static const char off[] = "secure-delete is off in this version: it can overwrite or lose files that you did not "
                          "choose. See docs/guia/limpieza.md\n";

TEST_CASE("it is off, even with permission to delete and after typing DELETE") {
    const Playground folder;
    const auto before = test_support::readTree(std::filesystem::current_path());
    for (const char* permission : {"", "1"}) {
        test_support::setVariable("DISKSENSE_ALLOW_DELETE", permission);
        for (const char* typed : {"", "DELETE\n", "borrar\n"}) {
            for (const auto& arguments : {std::vector<std::string>{"secure-delete", "a/old.tmp"},
                                          std::vector<std::string>{"secure-delete", "a/old.tmp", "--passes=1"},
                                          std::vector<std::string>{"secure-delete", "a/not-there", "--passes=2",
                                                                   "--verify=1", "--pattern=zero"}}) {
                const auto result = test_support::runCli(arguments, typed);

                CHECK(result.exitCode == 1);
                CHECK(result.output == "");
                CHECK(result.errors == off);
                CHECK(test_support::readTree(std::filesystem::current_path()) == before);
            }
        }
    }
}

TEST_CASE("wrong arguments are an error that names them") {
    const Playground folder;
    check({
        {{"secure-delete"}, 2, "", "file is required"},
        {{"secure-delete", "a/old.tmp", "--passes=abc"}, 2, "", "--passes: \"abc\" is not a whole number"},
        {{"secure-delete", "a/old.tmp", "--passes=99999999999"}, 2, "", "--passes: \"99999999999\""},
        {{"secure-delete", "a/old.tmp", "--passes=-1"}, 2, "", "--passes: \"-1\""},
        {{"secure-delete", "a/old.tmp", "--passes=0"}, 2, "", "--passes: \"0\""},
        {{"secure-delete", "a/old.tmp", "--passes=36"}, 2, "", "--passes: \"36\""},
        {{"secure-delete", "a/old.tmp", "--passes="}, 2, "", "--passes= has no value"},
        {{"secure-delete", "a/old.tmp", "--pattern=ones"}, 2, "", "--pattern: ones"},
        {{"secure-delete", "a/old.tmp", "--verify=yes"}, 2, "", "--verify: yes"},
        {{"secure-delete", "a/old.tmp", "b/alone.txt"}, 2, "", "not expected: b/alone.txt"},
        {{"secure-delete", "a/old.tmp", "a\033[2Jb\n[FILE] c"}, 2, "", "not expected: a?[2Jb?[FILE] c"},
    });
}
