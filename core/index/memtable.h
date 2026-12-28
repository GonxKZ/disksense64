#ifndef CORE_INDEX_MEMTABLE_H
#define CORE_INDEX_MEMTABLE_H

#include <vector>
#include <optional>
#include "core/model/model.h"

// MemTable structure (in-memory sorted table)
struct MemTable {
    struct Entry {
        VolumeId volumeId;
        FileId fileId;
        FileEntry fileEntry;
        bool deleted;

        Entry(VolumeId v, FileId f, const FileEntry& entry, bool del = false)
            : volumeId(v), fileId(f), fileEntry(entry), deleted(del) {}

        // Comparison operator for sorting
        bool operator<(const Entry& other) const {
            if (volumeId != other.volumeId) {
                return volumeId < other.volumeId;
            }
            return fileId < other.fileId;
        }
    };

    std::vector<Entry> entries;
    size_t size;

    MemTable();

    void put(const FileEntry& entry);

    void remove(VolumeId volumeId, FileId fileId);

    std::optional<FileEntry> get(VolumeId volumeId, FileId fileId) const;
};

#endif // CORE_INDEX_MEMTABLE_H
