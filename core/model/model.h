#ifndef CORE_MODEL_MODEL_H
#define CORE_MODEL_MODEL_H

#include <cstdint>
#include <string>
#include <vector>
#include <optional>
#include <memory>
#include <utility>

// Type definitions for our core data model
using VolumeId = uint64_t;
using FileId = uint64_t;
using PathId = uint64_t;

// File attributes structure
struct FileAttributes {
    bool readOnly : 1;
    bool hidden : 1;
    bool system : 1;
    bool directory : 1;
    bool archive : 1;
    bool temporary : 1;
    bool sparse : 1;
    bool reparsePoint : 1;
    bool compressed : 1;
    bool encrypted : 1;
    bool offline : 1;
    bool notContentIndexed : 1;
    bool virtualFile : 1;

    FileAttributes() : readOnly(false), hidden(false), system(false), directory(false),
                       archive(false), temporary(false), sparse(false), reparsePoint(false),
                       compressed(false), encrypted(false), offline(false),
                       notContentIndexed(false), virtualFile(false) {}
};

// Timestamps structure
struct FileTimestamps {
    uint64_t creationTime;     // FILETIME as 100-nanosecond intervals since January 1, 1601 UTC (0 if it is not known)
    uint64_t lastWriteTime;    // FILETIME as 100-nanosecond intervals
    uint64_t lastAccessTime;   // FILETIME as 100-nanosecond intervals
    uint64_t changeTime;       // FILETIME as 100-nanosecond intervals

    FileTimestamps() : creationTime(0), lastWriteTime(0), lastAccessTime(0), changeTime(0) {}
};

// File entry structure
struct FileEntry {
    // Both numbers together identify a file while its disk is mounted: st_dev and st_ino in Linux, and the serial
    // number of the volume and the index of the file in Windows. The hard links of a file have the same ones.
    VolumeId volumeId;
    FileId fileId;
    PathId pathId;
    std::string fullPath;
    uint64_t sizeLogical;      // Actual file size in bytes
    uint64_t sizeOnDisk;       // What the file takes up on the disk, which is less if it is sparse or compressed
    FileAttributes attributes;
    FileTimestamps timestamps;

    // Signatures, if somebody asked for them. An empty file has none, and neither do the ones of the programs, such as
    // the index: see Scanner::scanVolume()

    // Hash of the size, the first 16 KiB and the last 16 KiB. Two files with different ones are different, but two
    // files with the same one can differ in the middle
    std::optional<std::vector<uint8_t>> headTail16;
    std::optional<std::vector<uint8_t>> contentHash; // Hash of the whole file
    std::optional<std::vector<uint8_t>> perceptualHash; // Image/audio perceptual hash

    // Media information
    std::optional<std::pair<uint32_t, uint32_t>> imageDimensions; // width x height
    std::optional<uint64_t> audioDuration; // Duration in milliseconds

    FileEntry() : volumeId(0), fileId(0), pathId(0), sizeLogical(0), sizeOnDisk(0) {}

    FileEntry(VolumeId volId, FileId fId, PathId pId, uint64_t size)
        : volumeId(volId), fileId(fId), pathId(pId),
          sizeLogical(size), sizeOnDisk((size + 4095) & ~4095) { // 4KB cluster alignment
    }

    bool operator==(const FileEntry& other) const {
        return volumeId == other.volumeId &&
               fileId == other.fileId &&
               pathId == other.pathId &&
               sizeLogical == other.sizeLogical &&
               sizeOnDisk == other.sizeOnDisk;
    }

    bool operator!=(const FileEntry& other) const {
        return !(*this == other);
    }

    bool operator<(const FileEntry& other) const {
        if (volumeId != other.volumeId) {
            return volumeId < other.volumeId;
        }
        if (fileId != other.fileId) {
            return fileId < other.fileId;
        }
        return pathId < other.pathId;
    }
};

// Chunk information for content-defined chunking
struct FileChunk {
    uint64_t offset;
    uint64_t length;
    std::vector<uint8_t> hash; // BLAKE3/SHA-256 hash of the chunk

    FileChunk(uint64_t off, uint64_t len) : offset(off), length(len) {}
};

#endif // CORE_MODEL_MODEL_H
