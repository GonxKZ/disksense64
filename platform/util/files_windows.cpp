#ifdef _WIN32

#include "platform/util/files_system.h"

#include <windows.h>
#include <winioctl.h>

#include <algorithm>
#include <utility>

namespace fs = std::filesystem;

namespace platform {

namespace {

std::error_code last_error() { return {static_cast<int>(::GetLastError()), std::system_category()}; }

class Handle {
public:
    explicit Handle(HANDLE handle = INVALID_HANDLE_VALUE)
        : m_handle(handle) {}
    ~Handle() {
        if (*this)
            ::CloseHandle(m_handle);
    }
    Handle(Handle&& other) noexcept
        : m_handle(std::exchange(other.m_handle, INVALID_HANDLE_VALUE)) {}
    Handle& operator=(Handle&& other) noexcept {
        std::swap(m_handle, other.m_handle);
        return *this;
    }

    HANDLE get() const { return m_handle; }
    explicit operator bool() const { return m_handle != INVALID_HANDLE_VALUE; }

private:
    HANDLE m_handle;
};

constexpr DWORD kShareEverything = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;

// Opens a file or a folder. If it is a link, the link itself.
Handle open_place(const Place& place, DWORD access) {
    return Handle(::CreateFileW(place.path().c_str(), access, kShareEverything, nullptr, OPEN_EXISTING,
                                FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
}

std::uint64_t join(DWORD high, DWORD low) { return (static_cast<std::uint64_t>(high) << 32) | low; }

constexpr std::int64_t kTicksPerSecond = 10'000'000; // of 100 nanoseconds
constexpr std::int64_t kSecondsFrom1601To1970 = 11'644'473'600;

} // namespace

// Windows has no functions that work inside an open folder, so here a place is only its path
class OpenFolder {};

std::error_code open_folder(fs::path& path, std::shared_ptr<const OpenFolder>& folder) {
    std::error_code error;
    path = fs::canonical(path, error);
    if (error || !fs::is_directory(path, error))
        return error ? error : std::make_error_code(std::errc::not_a_directory);
    folder = std::make_shared<const OpenFolder>();
    return {};
}

std::error_code Place::look(FileStatus& status) const {
    const Handle file = open_place(*this, FILE_READ_ATTRIBUTES);
    BY_HANDLE_FILE_INFORMATION data;
    FILE_STANDARD_INFO standard;
    FILE_ATTRIBUTE_TAG_INFO tag;
    if (!file || !::GetFileInformationByHandle(file.get(), &data) ||
        !::GetFileInformationByHandleEx(file.get(), FileStandardInfo, &standard, sizeof(standard)) ||
        !::GetFileInformationByHandleEx(file.get(), FileAttributeTagInfo, &tag, sizeof(tag)))
        return last_error();
    status.identity.device = data.dwVolumeSerialNumber;
    status.identity.file = join(data.nFileIndexHigh, data.nFileIndexLow);
    status.identity.size = join(data.nFileSizeHigh, data.nFileSizeLow);
    status.identity.modified = join(data.ftLastWriteTime.dwHighDateTime, data.ftLastWriteTime.dwLowDateTime);
    // The files of OneDrive are reparse points as well, and they are not links
    const bool link = (tag.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) &&
                      (tag.ReparseTag == IO_REPARSE_TAG_SYMLINK || tag.ReparseTag == IO_REPARSE_TAG_MOUNT_POINT);
    status.kind = link                                                 ? FileKind::link
                  : (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ? FileKind::folder
                                                                       : FileKind::file;
    status.names = data.nNumberOfLinks;
    status.allocated = static_cast<std::uint64_t>(standard.AllocationSize.QuadPart);
    status.owner = status.group = status.permissions = 0;
    return {};
}

std::error_code move_without_replacing(const Place& from, const Place& to, const Place&) {
    // Without MOVEFILE_REPLACE_EXISTING nor MOVEFILE_COPY_ALLOWED it neither replaces nor goes to another disk
    if (!::MoveFileExW(from.path().c_str(), to.path().c_str(), MOVEFILE_WRITE_THROUGH))
        return last_error();
    return {};
}

std::error_code hide(const Place& place, const Place& hidden) { return move_without_replacing(place, hidden, hidden); }

std::error_code show(const Place& hidden, const Place& place) { return move_without_replacing(hidden, place, hidden); }

std::error_code exchange_in_one_step(const Place&, const Place&) {
    return std::make_error_code(std::errc::not_supported);
}

std::error_code add_name(const Place& file, const Place& name) {
    return ::CreateHardLinkW(name.path().c_str(), file.path().c_str(), nullptr) ? std::error_code() : last_error();
}

std::error_code remove_name(const Place& place) {
    const fs::path path = place.path();
    const DWORD attributes = ::GetFileAttributesW(path.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES)
        return last_error();
    const BOOL removed =
        (attributes & FILE_ATTRIBUTE_DIRECTORY) ? ::RemoveDirectoryW(path.c_str()) : ::DeleteFileW(path.c_str());
    return removed ? std::error_code() : last_error();
}

std::error_code read_link(const Place& link, fs::path& target) {
    std::error_code error;
    target = fs::read_symlink(link.path(), error);
    return error;
}

struct InputFile::State {
    Handle handle;
};

InputFile::InputFile()
    : m_state(std::make_unique<State>()) {}
InputFile::~InputFile() = default;

std::error_code InputFile::open(const Place& place) {
    FileStatus status;
    if (const std::error_code error = place.look(status))
        return error;
    if (status.kind != FileKind::file)
        return std::make_error_code(std::errc::not_supported);
    m_state->handle = open_place(place, GENERIC_READ);
    return m_state->handle ? std::error_code() : last_error();
}

std::error_code InputFile::read(char* block, std::size_t size, std::size_t& read) {
    read = 0;
    while (read < size) {
        DWORD part = 0;
        const DWORD wanted = static_cast<DWORD>(std::min<std::size_t>(size - read, 1 << 20));
        if (!::ReadFile(m_state->handle.get(), block + read, wanted, &part, nullptr))
            return last_error();
        if (part == 0)
            break;
        read += part;
    }
    return {};
}

std::error_code read_details(const Place& file, FileDetails& details) {
    FileStatus status;
    if (const std::error_code error = file.look(status))
        return error;
    const std::int64_t ticks = static_cast<std::int64_t>(status.identity.modified);
    details.seconds = ticks / kTicksPerSecond - kSecondsFrom1601To1970;
    details.nanoseconds = static_cast<std::int32_t>(ticks % kTicksPerSecond * 100);
    details.attributes.clear();
    return {};
}

std::error_code write_details(const Place& file, const FileDetails& details) {
    const Handle opened = open_place(file, FILE_WRITE_ATTRIBUTES);
    const std::uint64_t ticks = static_cast<std::uint64_t>(
        (details.seconds + kSecondsFrom1601To1970) * kTicksPerSecond + details.nanoseconds / 100);
    const FILETIME time{static_cast<DWORD>(ticks), static_cast<DWORD>(ticks >> 32)};
    if (!opened || !::SetFileTime(opened.get(), nullptr, nullptr, &time))
        return last_error();
    return {};
}

static std::error_code copy_empty_folder(const Place& from, const Place& to) {
    std::error_code error;
    if (!fs::is_empty(from.path(), error))
        return error ? error : std::make_error_code(std::errc::directory_not_empty);
    if (!::CreateDirectoryW(to.path().c_str(), nullptr))
        return last_error();
    FileDetails details;
    error = read_details(from, details);
    if (!error)
        error = write_details(to, details);
    if (error)
        ::RemoveDirectoryW(to.path().c_str());
    return error;
}

std::error_code copy_to(const Place& from, const Place& to) {
    FileStatus status;
    if (const std::error_code error = from.look(status))
        return error;
    if (status.kind == FileKind::folder)
        return copy_empty_folder(from, to);
    if (!::CopyFileExW(from.path().c_str(), to.path().c_str(), nullptr, nullptr, nullptr,
                       COPY_FILE_FAIL_IF_EXISTS | COPY_FILE_COPY_SYMLINK))
        return last_error();
    if (status.kind == FileKind::link)
        return {};
    const Handle copy = open_place(to, GENERIC_WRITE);
    if (copy && ::FlushFileBuffers(copy.get()))
        return {};
    const std::error_code error = last_error();
    ::DeleteFileW(to.path().c_str());
    return error;
}

std::error_code check_can_remove(const Place& place) {
    // Whoever can open it to delete it can take it away
    return open_place(place, DELETE) ? std::error_code() : last_error();
}

std::error_code sync_folder(const Place&) {
    return {}; // MOVEFILE_WRITE_THROUGH has already waited
}

std::error_code create_private_folder(const fs::path& path) {
    if (!path.is_absolute())
        return std::make_error_code(std::errc::invalid_argument);
    // The data of the programs are in the profile of the person, and what is created there has its permissions
    std::error_code error;
    fs::create_directories(path, error);
    if (!error && !fs::is_directory(path, error))
        return std::make_error_code(std::errc::not_a_directory);
    return error;
}

struct LockedFile::State {
    Handle handle;
};

LockedFile::LockedFile() = default;
LockedFile::~LockedFile() = default;
LockedFile::LockedFile(LockedFile&&) noexcept = default;
LockedFile& LockedFile::operator=(LockedFile&&) noexcept = default;

// While it is open, others can read it but not open it to write, which is what the lock is for
static HANDLE open_locked(const fs::path& path, DWORD creation) {
    return ::CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, creation, FILE_ATTRIBUTE_NORMAL,
                         nullptr);
}

std::error_code LockedFile::create(const fs::path& path, LockedFile& file) {
    Handle handle(open_locked(path, CREATE_NEW));
    if (!handle)
        return last_error();
    file.m_state = std::make_unique<State>(State{std::move(handle)});
    return {};
}

std::error_code LockedFile::open(const fs::path& path, LockedFile& file) {
    Handle handle(open_locked(path, OPEN_EXISTING));
    if (!handle)
        return ::GetLastError() == ERROR_SHARING_VIOLATION ? std::make_error_code(std::errc::device_or_resource_busy)
                                                           : last_error();
    file.m_state = std::make_unique<State>(State{std::move(handle)});
    return {};
}

bool LockedFile::in_use(const fs::path& path) {
    const Handle handle(::CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                      FILE_ATTRIBUTE_NORMAL, nullptr));
    return !handle && ::GetLastError() == ERROR_SHARING_VIOLATION;
}

std::error_code LockedFile::append(std::string_view text) {
    const HANDLE handle = m_state->handle.get();
    const LARGE_INTEGER zero{};
    LARGE_INTEGER end{};
    DWORD written = 0;
    if (!::SetFilePointerEx(handle, zero, &end, FILE_END))
        return last_error();
    if (::WriteFile(handle, text.data(), static_cast<DWORD>(text.size()), &written, nullptr) && written == text.size())
        return {};
    const std::error_code error = last_error();
    // Half a line would spoil the next one
    if (!::SetFilePointerEx(handle, end, nullptr, FILE_BEGIN) || !::SetEndOfFile(handle))
        return last_error();
    return error;
}

std::error_code LockedFile::sync() {
    return ::FlushFileBuffers(m_state->handle.get()) ? std::error_code() : last_error();
}

} // namespace platform

#endif // _WIN32
