#ifndef _WIN32

#include "core/scan/open_folder.h"

#include <cerrno>
#include <climits>
#include <dirent.h>
#include <fcntl.h>
#include <linux/magic.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <sys/vfs.h>
#include <unistd.h>

struct OpenFolder::System {
    bool followLinks;
    DIR* stream = nullptr;
    int descriptor = -1; // the one of the stream
    const dirent* item = nullptr;
};

static std::error_code lastError() { return {errno, std::system_category()}; }

// People look at the date of the last access to find what they no longer use, and reading a file changes it. Linux only
// lets the owner of the file avoid it.
static int openWithoutTrace(int folder, const char* name, int flags) {
    flags |= O_RDONLY | O_CLOEXEC;
    const int file = openat(folder, name, flags | O_NOATIME);
    return file == -1 && errno == EPERM ? openat(folder, name, flags) : file;
}

static uint64_t toFileTime(const statx_timestamp& time) {
    constexpr uint64_t SECONDS_FROM_1601_TO_1970 = 11'644'473'600;
    return (static_cast<uint64_t>(time.tv_sec) + SECONDS_FROM_1601_TO_1970) * 10'000'000 + time.tv_nsec / 100;
}

OpenFolder::OpenFolder(bool followLinks)
    : m_system(std::make_unique<System>(followLinks)) {}

OpenFolder::~OpenFolder() {
    if (m_system->stream)
        closedir(m_system->stream);
}

std::error_code OpenFolder::open(const std::string& path, bool isRoot) {
    // The system does not accept a path as long as PATH_MAX, but it does in several steps
    FileHandle parent;
    size_t start = 0;
    while (path.size() - start >= PATH_MAX) {
        const size_t end = path.rfind('/', start + PATH_MAX - 1);
        if (end == std::string::npos || end <= start)
            return std::make_error_code(std::errc::filename_too_long);
        parent = FileHandle(openat(parent.isValid() ? parent.get() : AT_FDCWD, path.substr(start, end - start).c_str(),
                                   O_PATH | O_DIRECTORY | O_CLOEXEC));
        if (!parent.isValid())
            return lastError();
        start = end + 1;
    }

    const bool followLink = isRoot || m_system->followLinks;
    FileHandle folder(openWithoutTrace(parent.isValid() ? parent.get() : AT_FDCWD, path.c_str() + start,
                                       O_DIRECTORY | (followLink ? 0 : O_NOFOLLOW)));
    if (!folder.isValid())
        return lastError();
    m_system->stream = fdopendir(folder.get());
    if (!m_system->stream)
        return lastError();
    m_system->descriptor = folder.release();
    return {};
}

std::pair<VolumeId, FileId> OpenFolder::identity() const {
    struct stat data{};
    fstat(m_system->descriptor, &data);
    return {data.st_dev, data.st_ino};
}

bool OpenFolder::isVirtual() const {
    struct statfs data{};
    return fstatfs(m_system->descriptor, &data) == 0 && (data.f_type == PROC_SUPER_MAGIC || data.f_type == SYSFS_MAGIC);
}

bool OpenFolder::next(std::string& name, std::error_code& error) {
    do {
        errno = 0; // readdir() does not touch it at the end of the folder
        m_system->item = readdir(m_system->stream);
        if (!m_system->item) {
            error.assign(errno, std::system_category());
            return false;
        }
        name = m_system->item->d_name;
    } while (name == "." || name == "..");
    return true;
}

std::error_code OpenFolder::describe(Kind& kind, FileEntry& entry) const {
    kind = Kind::Other;
    const unsigned char type = m_system->item->d_type;
    const bool isLink = type == DT_LNK;
    // Some disks do not say here what each thing is
    if (type != DT_REG && type != DT_DIR && type != DT_UNKNOWN && !(isLink && m_system->followLinks))
        return {};

    struct statx data{};
    const int flags = AT_NO_AUTOMOUNT | (m_system->followLinks ? 0 : AT_SYMLINK_NOFOLLOW);
    if (statx(m_system->descriptor, m_system->item->d_name, flags, STATX_BASIC_STATS | STATX_BTIME, &data) != 0)
        return lastError();
    if (S_ISREG(data.stx_mode))
        kind = Kind::File;
    else if (S_ISDIR(data.stx_mode))
        kind = Kind::Folder;

    entry.volumeId = makedev(data.stx_dev_major, data.stx_dev_minor);
    entry.fileId = data.stx_ino;
    entry.sizeLogical = data.stx_size;
    entry.sizeOnDisk = data.stx_blocks * 512; // the unit of statx, whatever the disk uses
    entry.attributes.readOnly = (data.stx_mode & S_IWUSR) == 0;
    entry.attributes.hidden = m_system->item->d_name[0] == '.';
    entry.attributes.directory = kind == Kind::Folder;
    entry.attributes.sparse = entry.sizeOnDisk < entry.sizeLogical;
    entry.attributes.reparsePoint = isLink;
    entry.timestamps.creationTime = (data.stx_mask & STATX_BTIME) != 0 ? toFileTime(data.stx_btime) : 0;
    entry.timestamps.lastWriteTime = toFileTime(data.stx_mtime);
    entry.timestamps.lastAccessTime = toFileTime(data.stx_atime);
    entry.timestamps.changeTime = toFileTime(data.stx_ctime);
    return {};
}

FileHandle OpenFolder::openFile(std::error_code& error) const {
    // The file could have become a pipe a moment ago. Without O_NONBLOCK, opening it would wait until somebody writes
    const int flags = O_NONBLOCK | O_NOCTTY | (m_system->followLinks ? 0 : O_NOFOLLOW);
    FileHandle file(openWithoutTrace(m_system->descriptor, m_system->item->d_name, flags));
    error = file.isValid() ? std::error_code() : lastError();
    return file;
}

#endif // _WIN32
