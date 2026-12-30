#include "tests/unit/index/index_support.h"

#include <doctest/doctest.h>

namespace test_support {

FileEntry fileEntry(const std::string& path, uint64_t size, FileId id) {
    FileEntry entry(1, id, 0, size);
    entry.fullPath = path;
    return entry;
}

std::vector<FileEntry> find(const FileIndex& index, const FileQuery& query) {
    std::vector<FileEntry> entries;
    const IndexError error = index.find(query, [&](const FileEntry& entry) {
        entries.push_back(entry);
        return true;
    });
    CHECK(error.reason == "");
    return entries;
}

Paths findPaths(const FileIndex& index, const FileQuery& query) {
    Paths paths;
    for (const auto& entry : find(index, query))
        paths.push_back(entry.fullPath);
    return paths;
}

std::vector<ScanRecord> findScans(const FileIndex& index, const std::string& folder) {
    std::vector<ScanRecord> scans;
    CHECK(index.scans(folder, scans).reason == "");
    return scans;
}

} // namespace test_support
