#ifndef CORE_CLEANUP_CLEANUP_H
#define CORE_CLEANUP_CLEANUP_H

#include <string>
#include <vector>
#include <cstdint>

struct CleanupOptions {
    bool simulateOnly = true;            // Do not delete, just report
    int olderThanDays = 0;               // Only consider files older than N days (0 = any)
    std::vector<std::string> extensions; // e.g. {".tmp", ".log"}
    bool removeEmptyDirs = true;         // Remove empty directories
    bool useQuarantine = false;          // Move files to quarantine instead of deleting
    std::string quarantineDir;           // Quarantine directory path (if empty, a default under root is used)
};

struct CleanupFinding {
    std::string path;
    uint64_t sizeBytes = 0;
    bool isDirectory = false;
};

struct CleanupReport {
    std::vector<CleanupFinding> candidates;
    uint64_t totalSize = 0;
};

// Analyze a directory for residue (temp files, logs, empty dirs)
CleanupReport cleanup_analyze(const std::string& rootPath, const CleanupOptions& opts);

// Apply cleanup according to report/options; returns number of items removed
size_t cleanup_apply(const CleanupReport& report, const CleanupOptions& opts);

// Undo files quarantined in a previous cleanup. Returns number of items restored.
size_t cleanup_undo_quarantine(const std::string& quarantineDir);

#endif // CORE_CLEANUP_CLEANUP_H
