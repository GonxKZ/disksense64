#include <doctest/doctest.h>

#include <optional>
#include <set>
#include <string>
#include <vector>

#include "core/ops/dedupe.h"
#include "core/scan/scanner.h"
#include "tests/support/test_support.h"

using test_support::TemporaryFolder;
using test_support::writeFile;

static std::vector<FileEntry> scan(const TemporaryFolder& folder, bool computeFullHash) {
    ScanOptions options;
    options.computeFullHash = computeFullHash;
    std::vector<FileEntry> files;
    Scanner().scanVolume(folder.path().string(), options,
                         [&](const ScanEvent& event) { files.push_back(event.fileEntry); });
    return files;
}

static auto hashesOf(const std::vector<FileEntry>& files) {
    std::set<std::optional<std::vector<uint8_t>>> hashes;
    for (const FileEntry& file : files)
        hashes.insert(file.contentHash);
    return hashes;
}

TEST_CASE("documents and videos that the search took for copies have different hashes") {
    TemporaryFolder folder;
    writeFile(folder.path() / "contract.txt", std::string(5000, 'A'));
    writeFile(folder.path() / "will.txt", std::string(5000, 'B'));
    std::string video(100 * 1024, 'v');
    writeFile(folder.path() / "holidays.mkv", video);
    video.replace(70 * 1024, 10 * 1024, 10 * 1024, 'w'); // far from both ends, which is what the signature sees
    writeFile(folder.path() / "birthday.mkv", video);
    LSMIndex index((folder.path() / "index").string());
    const Deduplicator search(index);

    const auto hashes = hashesOf(search.computeHashesForTesting(scan(folder, false)));

    CHECK(hashes.size() == 4);
    CHECK_FALSE(hashes.contains(std::nullopt));
    CHECK(hashes == hashesOf(scan(folder, true))); // the scanner and the search agree
}
