#include <doctest/doctest.h>

#include "tests/cli/support/cli.h"
#include "tests/support/test_support.h"

namespace fs = std::filesystem;
using test_support::runCli;

TEST_CASE("acting on the copies is off, even with permission to delete") {
    test_support::setVariable("DISKSENSE_ALLOW_DELETE", "1");
    test_support::TemporaryFolder folder;
    test_support::writeFile(folder.path() / "one.bin", std::string(5000, 'a'));
    test_support::writeFile(folder.path() / "two.bin", std::string(5000, 'a'));
    const auto before = test_support::readTree(folder.path());

    for (const char* action : {"--action=hardlink", "--action=move", "--action=delete"}) {
        CAPTURE(action);
        const auto result = runCli({"dedupe", folder.path().string(), action});

        CHECK(result.exitCode == 1);
        CHECK(result.errors == doctest::Contains("off in this version"));
        CHECK(result.errors == doctest::Contains("docs/guia/duplicados.md"));
        CHECK(test_support::readTree(folder.path()) == before);
        CHECK(fs::hard_link_count(folder.path() / "one.bin") == 1);
    }
}

TEST_CASE("the search does not say that there are no copies when there are") {
    test_support::TemporaryFolder folder;
    test_support::writeFile(folder.path() / "one.bin", std::string(5000, 'a'));
    test_support::writeFile(folder.path() / "two.bin", std::string(5000, 'a'));

    const auto result = runCli({"dedupe", folder.path().string()});

    CHECK(result.exitCode == 1);
    CHECK(result.output != doctest::Contains("No duplicates"));
    CHECK(result.errors == doctest::Contains("docs/guia/duplicados.md"));
}
