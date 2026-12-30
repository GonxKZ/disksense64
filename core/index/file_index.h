#ifndef CORE_INDEX_FILE_INDEX_H
#define CORE_INDEX_FILE_INDEX_H

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "core/model/model.h"

// Why something could not be done, or empty if it was done: if (const auto error = index.flush()) show(error.reason);
struct IndexError {
    std::string reason;
    explicit operator bool() const { return !reason.empty(); }
};

enum class FileOrder { Path, Size, Modified };

// Which files to read, and in which order. What is left empty does not limit anything. Both ends of a limit count.
// The ten largest ones of a folder: {.folder = "/a", .order = FileOrder::Size, .descending = true, .limit = 10}
struct FileQuery {
    std::string folder{};                  // With all the folders inside it
    std::string name{};                    // Part of the name. Capitals and the accents of Latin letters do not count
    std::vector<std::string> extensions{}; // Any of these, without the dot
    std::optional<uint64_t> minSize{};
    std::optional<uint64_t> maxSize{};
    std::optional<uint64_t> modifiedFrom{}; // In the unit of FileTimestamps
    std::optional<uint64_t> modifiedTo{};
    bool repeatedSize = false; // Only those with the size of another file of the folder: the copies are among them
    FileOrder order = FileOrder::Path;
    bool descending = false;
    std::optional<size_t> limit{};
};

// Gets the files one by one. It returns false when it does not want more.
using FileVisitor = std::function<bool(const FileEntry&)>;

enum class ScanState {
    Unfinished, // It is still running, or its program ended before it did
    Completed,
    Incomplete, // Something could not be read, or was lost because the index could not be saved
    Cancelled,
};

struct ScanRecord {
    std::string folder;
    std::chrono::system_clock::time_point started;
    ScanState state;
    // What it found. Both are 0 until it ends.
    uint64_t files;
    uint64_t bytes;
};

// How a scan ended
struct ScanOutcome {
    bool cancelled = false;
    // The files and folders that it could not read or did not enter. If it is not known which ones, the folder of the
    // scan itself.
    std::vector<std::string> unread{};
};

// The files that the scans have found, with one entry per path. They are in a SQLite file, so the next run finds them.
//
// Any method can be called from any thread, and the visitors can use the index too.
//
// put() and the methods that remove save their changes in groups, because each time it saves it has to wait for the
// disk. flush() saves what is waiting. So does the destructor, but it cannot say if something failed.
//
// If the file cannot be written (a full disk, a folder without permission) the index goes on in memory with everything
// it had, and every method that should have saved something returns the reason. If the file cannot be read either, this
// run only sees what comes from then on, and the reason says so.
//
// Paths are bytes in any encoding, except on Windows, where they have to be UTF-8, as the scans give them. They are
// saved whole, with the current folder in front of those that are relative, because another run can start in another
// folder.
//
// It does not save pathId, which is a hash of the path, nor the perceptual hash, the dimensions and the duration, which
// no scan fills.
class FileIndex {
public:
    // Does not touch the disk. The folder and the file are created when there is something to save.
    explicit FileIndex(const std::filesystem::path& folder);
    ~FileIndex();
    FileIndex(const FileIndex&) = delete;
    FileIndex& operator=(const FileIndex&) = delete;

    // Adds the file, or replaces the entry that has the same path
    IndexError put(const FileEntry& entry);
    IndexError removePath(const std::string& path);
    // The path and all that is inside it
    IndexError removeTree(const std::string& path);
    IndexError flush();

    // What is put between these two belongs to a scan of the folder. When it ends, the entries of the folder that it
    // has not found are removed, except those that it could not check: none after a cancelled scan, and none of what is
    // in the unread paths. Without a scan, put() works the same and nothing is removed. There is one scan at a time: if
    // another one begins, the first one stays as unfinished and removes nothing.
    IndexError beginScan(const std::string& folder);
    IndexError finishScan(const ScanOutcome& outcome = {});

    // It does not have all the files in memory at once: only 8 bytes of each one. What changes meanwhile, also by the
    // visitor, can be seen or not.
    IndexError find(const FileQuery& query, const FileVisitor& visit) const;
    // The scans of the folder, or all of them if it is empty, the oldest first
    IndexError scans(const std::string& folder, std::vector<ScanRecord>& records) const;

private:
    struct State;
    const std::unique_ptr<State> m_state;
};

#endif // CORE_INDEX_FILE_INDEX_H
