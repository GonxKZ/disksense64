#include <doctest/doctest.h>

#include "tests/cli/support/cli.h"
#include "tests/support/test_support.h"

TEST_CASE("it is off, even with permission to delete and after typing DELETE") {
    test_support::setVariable("DISKSENSE_ALLOW_DELETE", "1");
    test_support::TemporaryFolder folder;
    const auto file = folder.path() / "letter.txt";
    test_support::writeFile(file, "mine");
    const auto before = test_support::readTree(folder.path());

    const auto result = test_support::runCli({"secure-delete", file.string()}, "DELETE\n");

    CHECK(result.exitCode == 1);
    CHECK(result.errors == doctest::Contains("off in this version"));
    CHECK(result.errors == doctest::Contains("docs/guia/limpieza.md"));
    CHECK(test_support::readTree(folder.path()) == before);
}
