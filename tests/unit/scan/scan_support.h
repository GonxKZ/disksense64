#ifndef TESTS_UNIT_SCAN_SCAN_SUPPORT_H
#define TESTS_UNIT_SCAN_SCAN_SUPPORT_H

#include <filesystem>
#include <map>
#include <string>

#include "core/scan/scanner.h"
#include "tests/support/test_support.h"

namespace test_support {

struct ScannedFolder {
    ScanReport report;
    int events = 0;
    // Each file by its path inside the folder
    std::map<std::string, FileEntry> files;
};

inline ScannedFolder scanFolder(const std::filesystem::path& folder, const ScanOptions& options = {}) {
    ScannedFolder result;
    result.report = Scanner().scanVolume(folder.string(), options, [&](const ScanEvent& event) {
        ++result.events;
        result.files[event.fileEntry.fullPath.substr(folder.string().size() + 1)] = event.fileEntry;
    });
    return result;
}

inline void writeFiles(const std::filesystem::path& folder, int count) {
    for (int i = 0; i < count; ++i)
        writeFile(folder / std::to_string(i), "data");
}

} // namespace test_support

#endif // TESTS_UNIT_SCAN_SCAN_SUPPORT_H
