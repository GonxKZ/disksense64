#ifndef CORE_SCAN_SCANNER_H
#define CORE_SCAN_SCANNER_H

#include <string>
#include <vector>
#include <functional>
#include <atomic>
#include <memory>
#include <system_error>
#include <thread>
#include <utility>
#include "core/model/model.h"

// Scan event types
enum class ScanEventType {
    FileAdded,
    FileUpdated,
    FileRemoved
};

// Scan event structure
struct ScanEvent {
    ScanEventType type;
    FileEntry fileEntry;

    ScanEvent(ScanEventType t, FileEntry entry)
        : type(t)
        , fileEntry(std::move(entry)) {}
};

// Scan options
struct ScanOptions {
    bool useMftReader = false;        // Use MFT reader for faster scanning (requires admin)
    bool followReparsePoints = false; // Follow junctions and symlinks. Each folder is read once, so a loop ends
    bool computeHeadTail = true;      // Compute head/tail signatures
    bool computeFullHash = false;     // Compute full file hash (expensive)
    std::vector<std::string> excludePaths; // Folders and files to leave out, with all that they have inside
    uint64_t minFileSize = 0;         // Minimum file size to scan
    uint64_t maxFileSize = 0;         // Maximum file size to scan (0 = unlimited)
    std::vector<std::string> includeExtensions; // File extensions to include (* = all)
    std::vector<std::string> excludeExtensions; // File extensions to exclude
    bool crossFileSystems = false;              // Enter the other disks that are mounted inside the folder
};

// Something that a scan could not read, and why
struct UnreadPath {
    std::string path;
    std::error_code reason;
};

// What a scan has seen
struct ScanReport {
    enum class State {
        Completed,
        Cancelled,  // Something was left when somebody cancelled it
        Incomplete, // It has finished without what is in "unread"
    };

    State state = State::Completed;
    uint64_t files = 0; // The ones that the callback has received
    uint64_t bytes = 0; // The sum of their sizeLogical
    std::vector<UnreadPath> unread;
    // The folders of other disks, and /proc and /sys. It leaves them out on purpose, so the scan can be complete
    std::vector<std::string> notEntered;
};

// Scanner interface
class Scanner {
public:
    Scanner();
    ~Scanner();

    // Scan a folder and give each of its files to the callback, in this same thread. What the callback throws comes
    // out of here. If a file cannot be read, the callback does not receive it and the report names it.
    //
    // The files of platform::data_folder(), such as the index, come without hashes because opening them is not safe.
    //
    // A scanner does one scan at a time. If it is busy, the report says so and nothing is read.
    ScanReport scanVolume(const std::string& volumePath, const ScanOptions& options,
                          std::function<void(const ScanEvent&)> callback);

    // Cancel the scan in progress or, if there is none, the next one. Any thread can do it
    void cancel();

    // Check if scan is in progress
    bool isScanning() const;

private:
    std::atomic<bool> m_cancelled;
    std::atomic<bool> m_scanning;
};

#endif // CORE_SCAN_SCANNER_H
