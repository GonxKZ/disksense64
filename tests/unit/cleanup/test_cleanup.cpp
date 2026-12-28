#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "core/cleanup/cleanup.h"
#include "tests/support/test_support.h"

namespace fs = std::filesystem;

static std::vector<std::string> namesIn(const CleanupReport& report) {
    std::vector<std::string> names;
    for (const auto& candidate : report.candidates)
        names.push_back(fs::path(candidate.path).filename().string());
    std::sort(names.begin(), names.end());
    return names;
}

TEST_CASE("the analysis lists the chosen extensions and the empty folders, and nothing else") {
    test_support::TemporaryFolder folder;
    test_support::writeFile(folder.path() / "old.tmp", "temp");
    test_support::writeFile(folder.path() / "keep.txt", "mine");
    test_support::writeFile(folder.path() / "sub" / "keep.log", "mine too");
    fs::create_directory(folder.path() / "empty");
    const auto before = test_support::readTree(folder.path());

    CleanupOptions options;
    options.extensions = {".tmp"};
    const auto report = cleanup_analyze(folder.path().string(), options);

    CHECK(namesIn(report) == std::vector<std::string>{"empty", "old.tmp"});
    CHECK(test_support::readTree(folder.path()) == before);
}

TEST_CASE("simulating does not touch anything") {
    test_support::TemporaryFolder folder;
    test_support::writeFile(folder.path() / "old.log", "log");
    const auto before = test_support::readTree(folder.path());

    CleanupOptions options;
    options.simulateOnly = true;
    const auto report = cleanup_analyze(folder.path().string(), options);

    CHECK(report.candidates.size() == 1);
    CHECK(cleanup_apply(report, options) == 0);
    CHECK(test_support::readTree(folder.path()) == before);
}

TEST_CASE("applying takes the file out of its folder and keeps its content in the quarantine") {
    test_support::TemporaryFolder folder;
    test_support::writeFile(folder.path() / "will_move.log", "log");

    CleanupOptions options;
    options.simulateOnly = false;
    options.extensions = {".log"};
    options.removeEmptyDirs = false;
    options.quarantineDir = (folder.path() / "quarantine").string();
    const auto report = cleanup_analyze(folder.path().string(), options);

    CHECK(cleanup_apply(report, options) == 1);
    CHECK_FALSE(fs::exists(folder.path() / "will_move.log"));
    CHECK(test_support::readFile(folder.path() / "quarantine" / "will_move.log") == "log");
}
