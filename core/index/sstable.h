#ifndef CORE_INDEX_SSTABLE_H
#define CORE_INDEX_SSTABLE_H

#include <string>
#include <vector>
#include <optional>
#include "core/model/model.h"
#include "memtable.h"

class SSTable {
public:
    struct Header {
        uint32_t magic;
        uint32_t version;
        uint64_t entryCount;
        uint64_t minVolumeId;
        uint64_t maxVolumeId;
        uint64_t minFileId;
        uint64_t maxFileId;

        Header();
    };

    struct IndexEntry {
        VolumeId volumeId;
        FileId fileId;
        uint64_t offset;
        uint32_t size;
        bool deleted;

        IndexEntry();
    };

private:
    std::string m_filePath;
    void* m_mappedView;
    size_t m_fileSize;

    Header m_header;
    std::vector<IndexEntry> m_index;

public:
    SSTable(const std::string& filePath);
    ~SSTable();

    bool load();
    bool save(const MemTable& memTable);

    std::optional<FileEntry> get(VolumeId volumeId, FileId fileId) const;
    std::vector<FileEntry> getByVolume(VolumeId volumeId) const;
    std::vector<FileEntry> getBySize(uint64_t size) const;

    const Header& getHeader() const { return m_header; }
    const std::vector<IndexEntry>& getIndex() const { return m_index; }

    VolumeId getMinVolumeId() const { return m_header.minVolumeId; }
    VolumeId getMaxVolumeId() const { return m_header.maxVolumeId; }
    FileId getMinFileId() const { return m_header.minFileId; }
    FileId getMaxFileId() const { return m_header.maxFileId; }
};

#endif // CORE_INDEX_SSTABLE_H
