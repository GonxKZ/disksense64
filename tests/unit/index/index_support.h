#ifndef TESTS_UNIT_INDEX_INDEX_SUPPORT_H
#define TESTS_UNIT_INDEX_INDEX_SUPPORT_H

#include <cstdint>
#include <string>
#include <vector>

#include "core/index/file_index.h"

namespace test_support {

using Paths = std::vector<std::string>;

FileEntry fileEntry(const std::string& path, uint64_t size = 1, FileId id = 0);

// The files that the query finds, in the order in which they are given. It fails the test if they cannot be read.
std::vector<FileEntry> find(const FileIndex& index, const FileQuery& query = {});
Paths findPaths(const FileIndex& index, const FileQuery& query = {});

// Every scan that is saved, the oldest first
std::vector<ScanRecord> findScans(const FileIndex& index, const std::string& folder = "");

} // namespace test_support

#endif // TESTS_UNIT_INDEX_INDEX_SUPPORT_H
