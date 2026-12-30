// What one run of the console saves, seen by the next one.

#include <doctest/doctest.h>

#include <algorithm>
#include <regex>

#include "tests/cli/support/cli.h"
#include "tests/support/test_support.h"

using test_support::runCli;

// The path and the size of each entry of the JSON, sorted. It accepts any spacing between the fields.
static std::vector<std::string> exported(const std::filesystem::path& target) {
    const std::string json = test_support::readFile(target);
    const std::regex entry(R"re("path"\s*:\s*"([^"]*)"\s*,\s*"size"\s*:\s*(\d+))re");
    std::vector<std::string> files;
    for (std::sregex_iterator found(json.begin(), json.end(), entry), end; found != end; ++found)
        files.push_back((*found)[1].str() + ' ' + (*found)[2].str());
    std::sort(files.begin(), files.end());
    return files;
}

TEST_CASE("another run exports what was scanned, and scanning again does not repeat anything") {
    test_support::TemporaryFolder folder;
    std::vector<std::string> expected;
    for (size_t i = 0; i < 20; ++i) {
        const auto file = folder.path() / "files" / std::to_string(i % 3) / (std::to_string(i) + ".txt");
        test_support::writeFile(file, std::string(i * 1000, 'a'));
        expected.push_back(file.string() + ' ' + std::to_string(i * 1000));
    }
    std::sort(expected.begin(), expected.end());
    const auto target = folder.path() / "files.json";

    for (int run = 0; run < 2; ++run) {
        REQUIRE(runCli({"scan", (folder.path() / "files").string()}).exitCode == 0);
        REQUIRE(runCli({"export", "json", target.string()}).exitCode == 0);
        CHECK(exported(target) == expected);
    }
}
