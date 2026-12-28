#ifndef CORE_INDEX_LSM_INDEX_H
#define CORE_INDEX_LSM_INDEX_H

#include <cstdint>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>
#include "core/model/model.h"

// The files that the scans of this run have found, one entry per path. They are in memory: when the program ends,
// they are lost. Any method can be called from any thread.
//
// The path and flush() do nothing yet. They are here so that the programs already say where and when to save the
// index, and do not have to change when it is saved.
class LSMIndex {
public:
    explicit LSMIndex(const std::string& indexPath);

    // Adds the file, or replaces the entry that has the same path
    void put(const FileEntry& entry);

    void remove(VolumeId volumeId, FileId fileId);
    void removePath(const std::string& path);

    std::optional<FileEntry> get(VolumeId volumeId, FileId fileId) const;
    std::vector<FileEntry> getBySize(uint64_t size) const;
    std::vector<FileEntry> all() const;

    void flush();

private:
    mutable std::mutex m_mutex;
    std::map<std::string, FileEntry> m_byPath;
};

#endif // CORE_INDEX_LSM_INDEX_H
