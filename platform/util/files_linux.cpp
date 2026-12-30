#ifndef _WIN32

#include "platform/util/files_system.h"

#include <cerrno>
#include <cstdio>
#include <utility>
#include <vector>

#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <unistd.h>

namespace fs = std::filesystem;

namespace platform {

namespace {

std::error_code last_error() { return {errno, std::system_category()}; }

class Descriptor {
public:
    explicit Descriptor(int descriptor = -1)
        : m_descriptor(descriptor) {}
    ~Descriptor() {
        if (m_descriptor >= 0)
            ::close(m_descriptor);
    }
    Descriptor(Descriptor&& other) noexcept
        : m_descriptor(std::exchange(other.m_descriptor, -1)) {}
    Descriptor& operator=(Descriptor&& other) noexcept {
        std::swap(m_descriptor, other.m_descriptor);
        return *this;
    }

    int get() const { return m_descriptor; }
    explicit operator bool() const { return m_descriptor >= 0; }

private:
    int m_descriptor;
};

std::error_code read_all(int descriptor, char* block, std::size_t size, std::size_t& read) {
    read = 0;
    while (read < size) {
        const ssize_t part = ::read(descriptor, block + read, size - read);
        if (part < 0 && errno != EINTR)
            return last_error();
        if (part == 0)
            break;
        read += part > 0 ? static_cast<std::size_t>(part) : 0;
    }
    return {};
}

std::error_code write_all(int descriptor, const char* block, std::size_t size) {
    while (size > 0) {
        const ssize_t part = ::write(descriptor, block, size);
        if (part < 0 && errno != EINTR)
            return last_error();
        if (part > 0) {
            block += part;
            size -= static_cast<std::size_t>(part);
        }
    }
    return {};
}

} // namespace

class OpenFolder {
public:
    explicit OpenFolder(Descriptor descriptor)
        : m_descriptor(std::move(descriptor)) {}
    int descriptor() const { return m_descriptor.get(); }

private:
    Descriptor m_descriptor;
};

static int folder_of(const Place& place) { return place.folder().descriptor(); }

static const char* name_of(const Place& place) { return place.name().c_str(); }

// The path of what a descriptor or a link has
static std::error_code read_link(int folder, const char* name, fs::path& target) {
    std::string text(4096, '\0');
    const ssize_t size = ::readlinkat(folder, name, text.data(), text.size());
    if (size < 0)
        return last_error();
    text.resize(static_cast<std::size_t>(size));
    target = text;
    return {};
}

std::error_code open_folder(fs::path& path, std::shared_ptr<const OpenFolder>& folder) {
    // O_PATH is enough to work inside and also opens the folders that cannot be listed
    Descriptor descriptor(::open(path.c_str(), O_PATH | O_DIRECTORY | O_CLOEXEC));
    if (!descriptor)
        return last_error();
    // The system knows where it is. Following the links one by one would take a call for each part of the path.
    const std::string link = "/proc/self/fd/" + std::to_string(descriptor.get());
    fs::path real;
    std::error_code error = read_link(AT_FDCWD, link.c_str(), real);
    if (error || !real.is_absolute())
        real = fs::canonical(path, error);
    if (error)
        return error;
    path = real;
    folder = std::make_shared<const OpenFolder>(std::move(descriptor));
    return {};
}

std::error_code Place::look(FileStatus& status) const {
    struct stat data{};
    if (::fstatat(folder_of(*this), name_of(*this), &data, AT_SYMLINK_NOFOLLOW) != 0)
        return last_error();
    constexpr std::uint64_t kSecondsFrom1601To1970 = 11'644'473'600;
    status.identity.device = data.st_dev;
    status.identity.file = data.st_ino;
    status.identity.size = static_cast<std::uint64_t>(data.st_size);
    status.identity.modified = (static_cast<std::uint64_t>(data.st_mtim.tv_sec) + kSecondsFrom1601To1970) * 10'000'000 +
                               static_cast<std::uint64_t>(data.st_mtim.tv_nsec) / 100;
    status.kind = S_ISREG(data.st_mode)   ? FileKind::file
                  : S_ISDIR(data.st_mode) ? FileKind::folder
                  : S_ISLNK(data.st_mode) ? FileKind::link
                                          : FileKind::other;
    status.names = data.st_nlink;
    status.allocated = static_cast<std::uint64_t>(data.st_blocks) * 512;
    status.owner = data.st_uid;
    status.group = data.st_gid;
    status.permissions = data.st_mode & 07777;
    return {};
}

// std::errc::not_supported if the disk cannot do it like that: NFS, some of FUSE and others
static std::error_code rename_with(unsigned flags, const Place& from, const Place& to) {
    if (::renameat2(folder_of(from), name_of(from), folder_of(to), name_of(to), flags) == 0)
        return {};
    return errno == EINVAL || errno == ENOSYS ? std::make_error_code(std::errc::not_supported) : last_error();
}

// The only thing that a folder replaces is an empty folder, and this one is ours
static std::error_code move_folder(const Place& from, const Place& to) {
    if (::mkdirat(folder_of(to), name_of(to), 0700) != 0)
        return last_error();
    if (::renameat(folder_of(from), name_of(from), folder_of(to), name_of(to)) == 0)
        return {};
    const std::error_code error = last_error();
    ::unlinkat(folder_of(to), name_of(to), AT_REMOVEDIR);
    return error;
}

std::error_code hide(const Place& place, const Place& hidden) {
    const std::error_code error = rename_with(RENAME_NOREPLACE, place, hidden);
    if (error != std::errc::not_supported)
        return error;
    return ::renameat(folder_of(place), name_of(place), folder_of(hidden), name_of(hidden)) == 0 ? std::error_code()
                                                                                                 : last_error();
}

std::error_code show(const Place& hidden, const Place& place) {
    if (const std::error_code error = rename_with(RENAME_NOREPLACE, hidden, place); error != std::errc::not_supported)
        return error;
    FileStatus status;
    if (const std::error_code error = hidden.look(status))
        return error;
    if (status.kind == FileKind::folder)
        return move_folder(hidden, place);
    if (const std::error_code error = add_name(hidden, place))
        return error;
    const std::error_code error = remove_name(hidden);
    if (error && are_same_file(hidden, place))
        discard(place);
    return error;
}

std::error_code move_without_replacing(const Place& from, const Place& to, const Place& hidden) {
    if (const std::error_code error = rename_with(RENAME_NOREPLACE, from, to); error != std::errc::not_supported)
        return error;
    FileStatus status;
    if (const std::error_code error = from.look(status))
        return error;
    if (status.kind == FileKind::folder)
        return move_folder(from, to);
    // The old name has to go in the end, so it is better to know now that it cannot
    if (const std::error_code error = check_can_remove(from))
        return error;
    if (const std::error_code error = add_name(from, to))
        return error;
    const std::error_code error = remove_name_of(status.identity, from, hidden);
    if (!error)
        return error;
    // Somebody can have saved another file with the old name. After the first step it does not matter. Before it, that
    // one is the file that has now both names, and it only needs its own.
    [[maybe_unused]] const std::error_code undone = finish_move(to, from, to.sibling(hidden.name()));
    const bool has_moved = error == std::errc::no_such_file_or_directory && is_file(to, status.identity);
    return has_moved ? std::error_code() : error;
}

std::error_code exchange_in_one_step(const Place& one, const Place& other) {
    return rename_with(RENAME_EXCHANGE, one, other);
}

std::error_code add_name(const Place& file, const Place& name) {
    if (::linkat(folder_of(file), name_of(file), folder_of(name), name_of(name), 0) != 0)
        return last_error();
    return {};
}

std::error_code remove_name(const Place& place) {
    FileStatus status;
    if (const std::error_code error = place.look(status))
        return error;
    if (::unlinkat(folder_of(place), name_of(place), status.kind == FileKind::folder ? AT_REMOVEDIR : 0) != 0)
        return last_error();
    return {};
}

std::error_code read_link(const Place& link, fs::path& target) {
    return read_link(folder_of(link), name_of(link), target);
}

// Opens a file or a folder to read it, never what a link points to. A pipe does not stop it: it is an error.
static std::error_code open_to_read(const Place& place, Descriptor& descriptor, struct stat& status) {
    Descriptor opened(::openat(folder_of(place), name_of(place), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC));
    if (!opened || ::fstat(opened.get(), &status) != 0)
        return last_error();
    if (!S_ISREG(status.st_mode) && !S_ISDIR(status.st_mode))
        return std::make_error_code(std::errc::not_supported);
    descriptor = std::move(opened);
    return {};
}

struct InputFile::State {
    Descriptor descriptor;
};

InputFile::InputFile()
    : m_state(std::make_unique<State>()) {}
InputFile::~InputFile() = default;

std::error_code InputFile::open(const Place& place) {
    struct stat status{};
    const std::error_code error = open_to_read(place, m_state->descriptor, status);
    return !error && S_ISDIR(status.st_mode) ? std::make_error_code(std::errc::is_a_directory) : error;
}

std::error_code InputFile::read(char* block, std::size_t size, std::size_t& read) {
    return read_all(m_state->descriptor.get(), block, size, read);
}

static std::error_code read_details(int descriptor, FileDetails& details) {
    struct stat status{};
    if (::fstat(descriptor, &status) != 0)
        return last_error();
    details.seconds = status.st_mtim.tv_sec;
    details.nanoseconds = static_cast<std::int32_t>(status.st_mtim.tv_nsec);
    details.attributes.clear();

    // Linux does not admit longer lists or values
    std::vector<char> names(64 * 1024);
    std::vector<char> value(64 * 1024);
    const ssize_t size = ::flistxattr(descriptor, names.data(), names.size());
    if (size < 0)
        return errno == ENOTSUP ? std::error_code() : last_error();
    for (const char* name = names.data(); name < names.data() + size; name += std::string_view(name).size() + 1) {
        const ssize_t length = ::fgetxattr(descriptor, name, value.data(), value.size());
        if (length >= 0)
            details.attributes[name] = std::string(value.data(), static_cast<std::size_t>(length));
    }
    return {};
}

// The attributes that the system reserves for itself, or that this disk does not have, are left as they are
static std::error_code write_details(int descriptor, const FileDetails& details) {
    FileDetails current;
    if (const std::error_code error = read_details(descriptor, current))
        return error;
    for (const auto& [name, value] : current.attributes) {
        if (!details.attributes.contains(name))
            ::fremovexattr(descriptor, name.c_str());
    }
    for (const auto& [name, value] : details.attributes)
        ::fsetxattr(descriptor, name.c_str(), value.data(), value.size(), 0);

    const timespec times[] = {{0, UTIME_OMIT}, {static_cast<time_t>(details.seconds), details.nanoseconds}};
    if (::futimens(descriptor, times) != 0)
        return last_error();
    return {};
}

std::error_code read_details(const Place& file, FileDetails& details) {
    Descriptor descriptor;
    struct stat status{};
    const std::error_code error = open_to_read(file, descriptor, status);
    return error ? error : read_details(descriptor.get(), details);
}

std::error_code write_details(const Place& file, const FileDetails& details) {
    Descriptor descriptor;
    struct stat status{};
    if (const std::error_code error = open_to_read(file, descriptor, status))
        return error;
    if (const std::error_code error = write_details(descriptor.get(), details))
        return error;
    return ::fsync(descriptor.get()) == 0 ? std::error_code() : last_error();
}

// Leaves the copy with the owner, the permissions, the attributes and the date of the original, in the disk
static std::error_code finish_copy(int original, const struct stat& status, int copy) {
    mode_t permissions = status.st_mode & 07777;
    // Only the administrator can give a file to somebody else. Then it must not run with the rights of its new owner.
    if (::fchown(copy, status.st_uid, status.st_gid) != 0)
        permissions &= 0777;
    if (::fchmod(copy, permissions) != 0)
        return last_error();
    FileDetails details;
    if (const std::error_code error = read_details(original, details))
        return error;
    if (const std::error_code error = write_details(copy, details))
        return error;
    return ::fsync(copy) == 0 ? std::error_code() : last_error();
}

static std::error_code copy_file(int original, const struct stat& status, const Place& to) {
    const Descriptor copy(
        ::openat(folder_of(to), name_of(to), O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600));
    if (!copy)
        return last_error();
    std::vector<char> block(1024 * 1024);
    std::error_code error;
    std::size_t size = block.size();
    while (!error && size == block.size()) {
        error = read_all(original, block.data(), block.size(), size);
        if (!error)
            error = write_all(copy.get(), block.data(), size);
    }
    if (!error)
        error = finish_copy(original, status, copy.get());
    if (error)
        ::unlinkat(folder_of(to), name_of(to), 0);
    else // whoever compares it now reads the disk, not the memory
        ::posix_fadvise(copy.get(), 0, 0, POSIX_FADV_DONTNEED);
    return error;
}

static std::error_code copy_empty_folder(int original, const struct stat& status, const Place& from, const Place& to) {
    // If somebody puts a file in it later, nobody loses it: a full folder cannot be removed
    std::error_code error;
    if (!fs::is_empty(from.path(), error))
        return error ? error : std::make_error_code(std::errc::directory_not_empty);
    if (::mkdirat(folder_of(to), name_of(to), 0700) != 0)
        return last_error();
    const Descriptor copy(::openat(folder_of(to), name_of(to), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC));
    error = copy ? finish_copy(original, status, copy.get()) : last_error();
    if (error)
        ::unlinkat(folder_of(to), name_of(to), AT_REMOVEDIR);
    return error;
}

static std::error_code copy_link(const Place& from, const Place& to) {
    fs::path target;
    struct stat status{};
    if (const std::error_code error = read_link(from, target))
        return error;
    if (::fstatat(folder_of(from), name_of(from), &status, AT_SYMLINK_NOFOLLOW) != 0)
        return last_error();
    if (::symlinkat(target.c_str(), folder_of(to), name_of(to)) != 0)
        return last_error();
    const timespec times[] = {{0, UTIME_OMIT}, status.st_mtim};
    std::error_code error;
    if (::utimensat(folder_of(to), name_of(to), times, AT_SYMLINK_NOFOLLOW) != 0)
        error = last_error();
    if (!error)
        error = sync_folder(to);
    if (error)
        ::unlinkat(folder_of(to), name_of(to), 0);
    return error;
}

std::error_code copy_to(const Place& from, const Place& to) {
    FileStatus looked;
    if (const std::error_code error = from.look(looked))
        return error;
    if (looked.kind == FileKind::link)
        return copy_link(from, to);
    Descriptor original;
    struct stat status{};
    if (const std::error_code error = open_to_read(from, original, status))
        return error;
    return S_ISDIR(status.st_mode) ? copy_empty_folder(original.get(), status, from, to)
                                   : copy_file(original.get(), status, to);
}

std::error_code check_can_remove(const Place& place) {
    struct stat folder{};
    struct stat file{};
    if (::faccessat(folder_of(place), ".", W_OK | X_OK, AT_EACCESS) != 0 ||
        ::fstatat(folder_of(place), ".", &folder, 0) != 0 ||
        ::fstatat(folder_of(place), name_of(place), &file, AT_SYMLINK_NOFOLLOW) != 0)
        return last_error();
    // In a folder such as /tmp each one can only take away what is theirs
    const uid_t person = ::geteuid();
    if ((folder.st_mode & S_ISVTX) && person != 0 && person != folder.st_uid && person != file.st_uid)
        return std::make_error_code(std::errc::operation_not_permitted);
    return {};
}

std::error_code sync_folder(const Place& place) {
    const Descriptor folder(::openat(folder_of(place), ".", O_RDONLY | O_DIRECTORY | O_CLOEXEC));
    // Some network disks have nothing to wait for
    if (!folder || (::fsync(folder.get()) != 0 && errno != EINVAL && errno != ENOSYS && errno != ENOTSUP))
        return last_error();
    return {};
}

std::error_code create_private_folder(const fs::path& path) {
    if (!path.is_absolute())
        return std::make_error_code(std::errc::invalid_argument);
    struct stat status{};
    if (::mkdir(path.c_str(), 0700) == 0)
        return {};
    if (errno == ENOENT && path.has_relative_path()) {
        if (const std::error_code error = create_private_folder(path.parent_path()))
            return error;
        if (::mkdir(path.c_str(), 0700) == 0)
            return {};
    }
    if (errno != EEXIST || ::stat(path.c_str(), &status) != 0)
        return last_error();
    return S_ISDIR(status.st_mode) ? std::error_code() : std::make_error_code(std::errc::not_a_directory);
}

struct LockedFile::State {
    Descriptor descriptor;
};

LockedFile::LockedFile() = default;
LockedFile::~LockedFile() = default;
LockedFile::LockedFile(LockedFile&&) noexcept = default;
LockedFile& LockedFile::operator=(LockedFile&&) noexcept = default;

// These locks belong to the open file and not to the process, so they also work between threads
static struct flock whole_file() {
    struct flock lock{};
    lock.l_type = F_WRLCK;
    lock.l_whence = SEEK_SET;
    return lock;
}

std::error_code LockedFile::create(const fs::path& path, LockedFile& file) {
    Descriptor descriptor(::open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_APPEND | O_NOFOLLOW | O_CLOEXEC, 0600));
    if (!descriptor)
        return last_error();
    // Another process can have found it already and be looking at it. It will not take long.
    struct flock lock = whole_file();
    while (::fcntl(descriptor.get(), F_OFD_SETLKW, &lock) != 0) {
        if (errno != EINTR)
            return last_error();
    }
    file.m_state = std::make_unique<State>(State{std::move(descriptor)});
    return {};
}

std::error_code LockedFile::open(const fs::path& path, LockedFile& file) {
    Descriptor descriptor(::open(path.c_str(), O_WRONLY | O_APPEND | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC));
    if (!descriptor)
        return last_error();
    struct flock lock = whole_file();
    if (::fcntl(descriptor.get(), F_OFD_SETLK, &lock) != 0)
        return errno == EAGAIN || errno == EACCES ? std::make_error_code(std::errc::device_or_resource_busy)
                                                  : last_error();
    file.m_state = std::make_unique<State>(State{std::move(descriptor)});
    return {};
}

bool LockedFile::in_use(const fs::path& path) {
    const Descriptor descriptor(::open(path.c_str(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC));
    struct flock lock = whole_file();
    return descriptor && ::fcntl(descriptor.get(), F_OFD_GETLK, &lock) == 0 && lock.l_type != F_UNLCK;
}

std::error_code LockedFile::append(std::string_view text) {
    const int descriptor = m_state->descriptor.get();
    struct stat before{};
    if (::fstat(descriptor, &before) != 0)
        return last_error();
    const std::error_code error = write_all(descriptor, text.data(), text.size());
    // Half a line would spoil the next one
    if (error && ::ftruncate(descriptor, before.st_size) != 0)
        return last_error();
    return error;
}

std::error_code LockedFile::sync() {
    return ::fdatasync(m_state->descriptor.get()) == 0 ? std::error_code() : last_error();
}

} // namespace platform

#endif // _WIN32
