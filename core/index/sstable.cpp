#include "sstable.h"
#include "libs/utils/utils.h"
#include <algorithm>

SSTable::Header::Header() : magic(0x494E4458), version(1), entryCount(0),
                           minVolumeId(0), maxVolumeId(0), minFileId(0), maxFileId(0) {}

SSTable::IndexEntry::IndexEntry() : volumeId(0), fileId(0), offset(0), size(0), deleted(false) {}

SSTable::SSTable(const std::string& filePath)
    : m_filePath(filePath), m_mappedView(nullptr), m_fileSize(0) {
}

SSTable::~SSTable() {
    if (m_mappedView) {
        FileUtils::unmap_view_of_file(m_mappedView, m_fileSize);
    }
}

bool SSTable::load() {
    file_handle_t hFile = FileUtils::open_file(m_filePath, true);
    if (!FileUtils::is_valid_handle(hFile)) {
        return false;
    }

    m_fileSize = FileUtils::get_file_size(hFile);
    if (m_fileSize < sizeof(Header)) {
        FileUtils::close_file(hFile);
        return false;
    }

    m_mappedView = FileUtils::map_view_of_file(hFile, m_fileSize);
    FileUtils::close_file(hFile);

    if (!m_mappedView) {
        return false;
    }

    m_header = *static_cast<const Header*>(m_mappedView);

    if (m_header.magic != 0x494E4458) { // "INDX"
        FileUtils::unmap_view_of_file(m_mappedView, m_fileSize);
        m_mappedView = nullptr;
        return false;
    }

    const char* pData = static_cast<const char*>(m_mappedView);
    const IndexEntry* pIndex = reinterpret_cast<const IndexEntry*>(pData + sizeof(Header));

    m_index.reserve(static_cast<size_t>(m_header.entryCount));
    for (uint64_t i = 0; i < m_header.entryCount; ++i) {
        m_index.push_back(pIndex[i]);
    }

    return true;
}

bool SSTable::save(const MemTable& memTable) {
    std::vector<MemTable::Entry> entries;
    entries.reserve(memTable.entries.size());

    for (const auto& entry : memTable.entries) {
        if (!entry.deleted) {
            entries.push_back(entry);
        }
    }

    std::sort(entries.begin(), entries.end());

    size_t headerSize = sizeof(Header);
    size_t indexSize = entries.size() * sizeof(IndexEntry);
    size_t dataSize = 0;

    for (const auto& entry : entries) {
        dataSize += sizeof(FileEntry);
    }

    m_fileSize = headerSize + indexSize + dataSize;

    file_handle_t hFile = FileUtils::create_mapped_file(m_filePath, m_fileSize);
    if (!FileUtils::is_valid_handle(hFile)) {
        return false;
    }

    m_mappedView = FileUtils::map_view_of_file(hFile, m_fileSize);
    FileUtils::close_file(hFile);

    if (!m_mappedView) {
        return false;
    }

    Header* pHeader = static_cast<Header*>(m_mappedView);
    pHeader->magic = 0x494E4458; // "INDX"
    pHeader->version = 1;
    pHeader->entryCount = entries.size();

    if (!entries.empty()) {
        pHeader->minVolumeId = entries.front().volumeId;
        pHeader->maxVolumeId = entries.back().volumeId;
        pHeader->minFileId = entries.front().fileId;
        pHeader->maxFileId = entries.back().fileId;
    }

    m_header = *pHeader;

    IndexEntry* pIndex = reinterpret_cast<IndexEntry*>(static_cast<char*>(m_mappedView) + sizeof(Header));
    uint64_t offset = sizeof(Header) + indexSize;

    for (size_t i = 0; i < entries.size(); ++i) {
        const auto& entry = entries[i];
        pIndex[i].volumeId = entry.volumeId;
        pIndex[i].fileId = entry.fileId;
        pIndex[i].offset = offset;
        pIndex[i].size = sizeof(FileEntry);
        pIndex[i].deleted = false;

        offset += pIndex[i].size;
    }

    char* pData = static_cast<char*>(m_mappedView) + sizeof(Header) + indexSize;
    for (size_t i = 0; i < entries.size(); ++i) {
        const auto& entry = entries[i];
        *reinterpret_cast<FileEntry*>(pData) = entry.fileEntry;
        pData += sizeof(FileEntry);
    }

    m_index.reserve(entries.size());
    for (size_t i = 0; i < entries.size(); ++i) {
        m_index.push_back(pIndex[i]);
    }

    return true;
}

std::optional<FileEntry> SSTable::get(VolumeId volumeId, FileId fileId) const {
    if (!m_mappedView) {
        return std::nullopt;
    }

    IndexEntry searchKey;
    searchKey.volumeId = volumeId;
    searchKey.fileId = fileId;

    auto it = std::lower_bound(m_index.begin(), m_index.end(), searchKey,
        [](const IndexEntry& a, const IndexEntry& b) {
            if (a.volumeId != b.volumeId) {
                return a.volumeId < b.volumeId;
            }
            return a.fileId < b.fileId;
        });

    if (it != m_index.end() && it->volumeId == volumeId && it->fileId == fileId) {
        if (it->deleted) {
            return std::nullopt;
        }

        const char* pData = static_cast<const char*>(m_mappedView);
        const FileEntry* pEntry = reinterpret_cast<const FileEntry*>(pData + it->offset);
        return *pEntry;
    }

    return std::nullopt;
}

std::vector<FileEntry> SSTable::getByVolume(VolumeId volumeId) const {
    std::vector<FileEntry> results;

    if (!m_mappedView) {
        return results;
    }

    auto lower = std::lower_bound(m_index.begin(), m_index.end(), volumeId,
        [](const IndexEntry& entry, VolumeId volId) {
            return entry.volumeId < volId;
        });

    auto upper = std::upper_bound(m_index.begin(), m_index.end(), volumeId,
        [](VolumeId volId, const IndexEntry& entry) {
            return volId < entry.volumeId;
        });

    for (auto it = lower; it != upper; ++it) {
        if (!it->deleted) {
            const char* pData = static_cast<const char*>(m_mappedView);
            const FileEntry* pEntry = reinterpret_cast<const FileEntry*>(pData + it->offset);
            results.push_back(*pEntry);
        }
    }

    return results;
}

std::vector<FileEntry> SSTable::getBySize(uint64_t size) const {
    std::vector<FileEntry> results;

    if (!m_mappedView) {
        return results;
    }

    for (const auto& entry : m_index) {
        if (!entry.deleted) {
            const char* pData = static_cast<const char*>(m_mappedView);
            const FileEntry* pEntry = reinterpret_cast<const FileEntry*>(pData + entry.offset);
            if (pEntry->sizeLogical == size) {
                results.push_back(*pEntry);
            }
        }
    }

    return results;
}
