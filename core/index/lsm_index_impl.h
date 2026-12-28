#ifndef CORE_INDEX_LSM_INDEX_IMPL_H
#define CORE_INDEX_LSM_INDEX_IMPL_H

#include <vector>
#include <map>
#include <string>
#include <memory>
#include <mutex>
#include <thread>
#include <atomic>
#include <functional>
#include "core/model/model.h"
#include "memtable.h"
#include "sstable.h"

class LSMIndexImpl {
public:
    LSMIndexImpl(const std::string& indexPath, size_t memtableSize);
    ~LSMIndexImpl();

    void put(const FileEntry& entry);
    void remove(VolumeId volumeId, FileId fileId);
    std::optional<FileEntry> get(VolumeId volumeId, FileId fileId);
    std::vector<FileEntry> getByVolume(VolumeId volumeId);
    void flush();
    void compact();
    void startCompaction();
    void stopCompaction();

private:
    std::string m_indexPath;
    size_t m_memtableSize;
    std::unique_ptr<MemTable> m_memTable;
    std::unique_ptr<MemTable> m_immMemTable;
    std::vector<std::vector<std::unique_ptr<SSTable>>> m_sstables;
    mutable std::mutex m_mutex;
    mutable std::mutex m_flushMutex;
    std::atomic<bool> m_compactionRunning;
    std::unique_ptr<std::thread> m_compactionThread;

    std::string getSSTableFileName(int level, int number) const;
};

#endif // CORE_INDEX_LSM_INDEX_IMPL_H
