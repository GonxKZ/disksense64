#ifndef PLATFORM_UTIL_TRASH_LINUX_H
#define PLATFORM_UTIL_TRASH_LINUX_H

// How trash_linux.cpp is made, for its tests: they cannot mount a disk.

#include "platform/util/trash.h"

#include <sys/types.h>

namespace platform {

// A folder with files/, info/ and nothing else that matters here
struct TrashFolder {
    std::filesystem::path path;
    std::filesystem::path base; // where the relative paths of its notes start; a real path, without links
    bool home = false;          // the others can only have files that were in their disk
};

// The trash of a person in the disk that is mounted in `top`, in order of preference. If `create` is false, only those
// that are there. It skips the ones that somebody else may have prepared.
std::vector<TrashFolder> trash_folders_at(const std::filesystem::path& top, uid_t person, bool create);

std::vector<TrashEntry> entries_of(const TrashFolder& trash);

} // namespace platform

#endif // PLATFORM_UTIL_TRASH_LINUX_H
