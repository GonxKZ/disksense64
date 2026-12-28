#include "memtable.h"
#include <algorithm>

MemTable::MemTable() : size(0) {}

void MemTable::put(const FileEntry& entry) {
    entries.emplace_back(entry.volumeId, entry.fileId, entry);
    size += sizeof(Entry) + entry.sizeLogical;
}

void MemTable::remove(VolumeId volumeId, FileId fileId) {
    entries.emplace_back(volumeId, fileId, FileEntry(), true);
    size += sizeof(Entry);
}

std::optional<FileEntry> MemTable::get(VolumeId volumeId, FileId fileId) const {
    for (auto it = entries.rbegin(); it != entries.rend(); ++it) {
        if (it->volumeId == volumeId && it->fileId == fileId) {
            if (it->deleted) {
                return std::nullopt;
            }
            return it->fileEntry;
        }
    }
    return std::nullopt;
}
