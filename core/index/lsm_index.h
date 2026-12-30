#ifndef CORE_INDEX_LSM_INDEX_H
#define CORE_INDEX_LSM_INDEX_H

#include <cstdint>
#include <optional>
#include <vector>

#include "core/index/file_index.h"

// FileIndex with the methods that the programs already used. New code uses FileIndex.
//
// Those programs do not look at the errors, so flush() and the methods that read also write them to the standard error.
class LSMIndex : public FileIndex {
public:
    using FileIndex::FileIndex;

    IndexError flush();
    std::vector<FileEntry> all() const;

    // Each call goes through all the files of the index
    void remove(VolumeId volumeId, FileId fileId);
    std::optional<FileEntry> get(VolumeId volumeId, FileId fileId) const;
    std::vector<FileEntry> getBySize(uint64_t size) const;

private:
    std::vector<FileEntry> read(const FileQuery& query) const;
};

#endif // CORE_INDEX_LSM_INDEX_H
