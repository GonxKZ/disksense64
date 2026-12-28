#include <doctest/doctest.h>

#include "tests/cli/support/cli.h"
#include "tests/support/test_support.h"

using test_support::runCli;

TEST_CASE("without a saved scan it fails, says why and does not create the file") {
    test_support::TemporaryFolder folder;
    for (const char* format : {"json", "csv"}) {
        CAPTURE(format);
        const auto target = folder.path() / (std::string("files.") + format);

        const auto result = runCli({"export", format, target.string()});

        CHECK(result.exitCode == 1);
        CHECK(result.errors == doctest::Contains("no saved scan"));
        CHECK(result.output != doctest::Contains("Exported"));
        CHECK_FALSE(std::filesystem::exists(target));
    }
}
