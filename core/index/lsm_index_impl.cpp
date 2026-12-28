#include "lsm_index_impl.h"
#include "libs/utils/utils.h"
#include <algorithm>

LSMIndexImpl::LSMIndexImpl(const std::string& indexPath, size_t memtableSize)
    : m_indexPath(indexPath), m_memtableSize(memtableSize), m_compactionRunning(false) {
    FileUtils::create_directory(indexPath);
    m_memTable = std::make_unique<MemTable>();
}

LSMIndexImpl::~LSMIndexImpl() {
    stopCompaction();
    flush();
}

void LSMIndexImpl::put(const FileEntry& entry) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_memTable->put(entry);
    if (m_memTable->size >= m_memtableSize) {
        flush();
    }
}

void LSMIndexImpl::remove(VolumeId volumeId, FileId fileId) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_memTable->remove(volumeId, fileId);
    if (m_memTable->size >= m_memtableSize) {
        flush();
    }
}

std::optional<FileEntry> LSMIndexImpl::get(VolumeId volumeId, FileId fileId) {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto result = m_memTable->get(volumeId, fileId);
    if (result.has_value()) {
        return result;
    }

    if (m_immMemTable) {
        result = m_immMemTable->get(volumeId, fileId);
        if (result.has_value()) {
            return result;
        }
    }

    for (int level = static_cast<int>(m_sstables.size()) - 1; level >= 0; --level) {
        for (auto it = m_sstables[level].rbegin(); it != m_sstables[level].rend(); ++it) {
            result = (*it)->get(volumeId, fileId);
            if (result.has_value()) {
                return result;
            }
        }
    }

    return std::nullopt;
}

std::vector<FileEntry> LSMIndexImpl::getByVolume(VolumeId volumeId) {
    std::vector<FileEntry> results;
    std::lock_guard<std::mutex> lock(m_mutex);
    
    // Check memtable
    for (const auto& entry : m_memTable->entries) {
        if (entry.volumeId == volumeId && !entry.deleted) {
            results.push_back(entry.fileEntry);
        }
    }
    
    // Check immutable memtable if it exists
    if (m_immMemTable) {
        for (const auto& entry : m_immMemTable->entries) {
            if (entry.volumeId == volumeId && !entry.deleted) {
                results.push_back(entry.fileEntry);
            }
        }
    }
    
    // Check SSTables
    for (const auto& level : m_sstables) {
        for (const auto& sstable : level) {
            // Query each SSTable for entries with the specified volumeId
            std::vector<FileEntry> sstableResults = sstable->getByVolume(volumeId);
            results.insert(results.end(), sstableResults.begin(), sstableResults.end());
        }
    }
    
    return results;
}

void LSMIndexImpl::flush() {
    std::lock_guard<std::mutex> flushLock(m_flushMutex);
    std::lock_guard<std::mutex> lock(m_mutex);

    if (m_memTable->entries.empty()) {
        return;
    }

    m_immMemTable = std::move(m_memTable);
    m_memTable = std::make_unique<MemTable>();

    std::sort(m_immMemTable->entries.begin(), m_immMemTable->entries.end());

    auto sstable = std::make_unique<SSTable>(getSSTableFileName(0, 0));
    sstable->save(*m_immMemTable);

    if (m_sstables.empty()) {
        m_sstables.resize(1);
    }
    m_sstables[0].push_back(std::move(sstable));

    m_immMemTable.reset();
}

void LSMIndexImpl::compact() {}

void LSMIndexImpl::startCompaction() {
    if (m_compactionRunning.exchange(true)) {
        return;
    }

    m_compactionThread = std::make_unique<std::thread>([this]() {
        while (m_compactionRunning) {
            compact();
            std::this_thread::sleep_for(std::chrono::seconds(10));
        }
    });
}

void LSMIndexImpl::stopCompaction() {
    if (!m_compactionRunning.exchange(false)) {
        return;
    }

    if (m_compactionThread && m_compactionThread->joinable()) {
        m_compactionThread->join();
    }
    m_compactionThread.reset();
}

std::string LSMIndexImpl::getSSTableFileName(int level, int number) const {
    return m_indexPath + "/sstable_" + std::to_string(level) + "_" + std::to_string(number) + ".dat";
}