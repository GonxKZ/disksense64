#include "lsm_index.h"

LSMIndex::LSMIndex(const std::string& /*indexPath*/) {}

void LSMIndex::put(const FileEntry& entry) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_byPath.insert_or_assign(entry.fullPath, entry);
}

void LSMIndex::remove(VolumeId volumeId, FileId fileId) {
    std::lock_guard<std::mutex> lock(m_mutex);
    std::erase_if(m_byPath,
                  [&](const auto& item) { return item.second.volumeId == volumeId && item.second.fileId == fileId; });
}

void LSMIndex::removePath(const std::string& path) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_byPath.erase(path);
}

std::optional<FileEntry> LSMIndex::get(VolumeId volumeId, FileId fileId) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    for (const auto& [path, entry] : m_byPath) {
        if (entry.volumeId == volumeId && entry.fileId == fileId)
            return entry;
    }
    return std::nullopt;
}

std::vector<FileEntry> LSMIndex::getBySize(uint64_t size) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    std::vector<FileEntry> entries;
    for (const auto& [path, entry] : m_byPath) {
        if (entry.sizeLogical == size)
            entries.push_back(entry);
    }
    return entries;
}

std::vector<FileEntry> LSMIndex::all() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    std::vector<FileEntry> entries;
    entries.reserve(m_byPath.size());
    for (const auto& [path, entry] : m_byPath)
        entries.push_back(entry);
    return entries;
}

void LSMIndex::flush() {}
