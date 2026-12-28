#include "lsm_index.h"

#include <iostream>

static void report(const IndexError& error) {
    if (error)
        std::cerr << error.reason << std::endl;
}

IndexError LSMIndex::flush() {
    IndexError error = FileIndex::flush();
    report(error);
    return error;
}

void LSMIndex::remove(VolumeId volumeId, FileId fileId) {
    // With hard links, several paths have the same number
    for (const FileEntry& entry : read({})) {
        if (entry.volumeId == volumeId && entry.fileId == fileId)
            removePath(entry.fullPath);
    }
}

std::optional<FileEntry> LSMIndex::get(VolumeId volumeId, FileId fileId) const {
    std::optional<FileEntry> found;
    report(find({}, [&](const FileEntry& entry) {
        if (entry.volumeId == volumeId && entry.fileId == fileId)
            found = entry;
        return !found;
    }));
    return found;
}

std::vector<FileEntry> LSMIndex::getBySize(uint64_t size) const {
    FileQuery query;
    query.minSize = size;
    query.maxSize = size;
    return read(query);
}

std::vector<FileEntry> LSMIndex::all() const { return read({}); }

std::vector<FileEntry> LSMIndex::read(const FileQuery& query) const {
    std::vector<FileEntry> entries;
    report(find(query, [&](const FileEntry& entry) {
        entries.push_back(entry);
        return true;
    }));
    return entries;
}
