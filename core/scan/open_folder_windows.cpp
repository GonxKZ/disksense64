#ifdef _WIN32

#include "core/scan/open_folder.h"

#include <string_view>
#include <vector>
#include <windows.h>

struct OpenFolder::System {
    bool followLinks;
    std::wstring path;
    FileHandle folder;
    BY_HANDLE_FILE_INFORMATION data{};
    // The system writes here several things at once, aligned to 8 bytes
    std::vector<uint64_t> buffer = std::vector<uint64_t>(8 * 1024);
    const FILE_ID_BOTH_DIR_INFO* item = nullptr;

    std::wstring_view name() const { return {item->FileName, item->FileNameLength / sizeof(wchar_t)}; }
    std::wstring pathOfItem() const { return (path + L'\\').append(name()); }
    // OneDrive marks its files as special too, but they are not links
    bool isLink() const {
        return (item->FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0 && IsReparseTagNameSurrogate(item->EaSize);
    }
};

static constexpr DWORD SHARE_ALL = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;

static std::error_code lastError() { return {static_cast<int>(GetLastError()), std::system_category()}; }

static uint64_t join(DWORD high, DWORD low) { return (uint64_t{high} << 32) | low; }

static uint64_t toFileTime(const FILETIME& time) { return join(time.dwHighDateTime, time.dwLowDateTime); }

static FileAttributes toAttributes(DWORD attributes) {
    FileAttributes result;
    result.readOnly = (attributes & FILE_ATTRIBUTE_READONLY) != 0;
    result.hidden = (attributes & FILE_ATTRIBUTE_HIDDEN) != 0;
    result.system = (attributes & FILE_ATTRIBUTE_SYSTEM) != 0;
    result.directory = (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    result.archive = (attributes & FILE_ATTRIBUTE_ARCHIVE) != 0;
    result.temporary = (attributes & FILE_ATTRIBUTE_TEMPORARY) != 0;
    result.sparse = (attributes & FILE_ATTRIBUTE_SPARSE_FILE) != 0;
    result.reparsePoint = (attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
    result.compressed = (attributes & FILE_ATTRIBUTE_COMPRESSED) != 0;
    result.encrypted = (attributes & FILE_ATTRIBUTE_ENCRYPTED) != 0;
    result.offline = (attributes & FILE_ATTRIBUTE_OFFLINE) != 0;
    result.notContentIndexed = (attributes & FILE_ATTRIBUTE_NOT_CONTENT_INDEXED) != 0;
    result.virtualFile = (attributes & FILE_ATTRIBUTE_VIRTUAL) != 0;
    return result;
}

// What a link leads to
static std::error_code describeTarget(const std::wstring& path, FileEntry& entry) {
    const FileHandle file(CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES, SHARE_ALL, nullptr, OPEN_EXISTING,
                                      FILE_FLAG_BACKUP_SEMANTICS, nullptr));
    BY_HANDLE_FILE_INFORMATION data;
    FILE_STANDARD_INFO sizes;
    FILE_BASIC_INFO dates;
    if (!file.isValid() || !GetFileInformationByHandle(file.get(), &data) ||
        !GetFileInformationByHandleEx(file.get(), FileStandardInfo, &sizes, sizeof(sizes)) ||
        !GetFileInformationByHandleEx(file.get(), FileBasicInfo, &dates, sizeof(dates)))
        return lastError();
    entry.volumeId = data.dwVolumeSerialNumber;
    entry.fileId = join(data.nFileIndexHigh, data.nFileIndexLow);
    entry.sizeLogical = static_cast<uint64_t>(sizes.EndOfFile.QuadPart);
    entry.sizeOnDisk = static_cast<uint64_t>(sizes.AllocationSize.QuadPart);
    entry.attributes = toAttributes(data.dwFileAttributes);
    entry.attributes.reparsePoint = true;
    entry.timestamps.creationTime = toFileTime(data.ftCreationTime);
    entry.timestamps.lastWriteTime = toFileTime(data.ftLastWriteTime);
    entry.timestamps.lastAccessTime = toFileTime(data.ftLastAccessTime);
    entry.timestamps.changeTime = static_cast<uint64_t>(dates.ChangeTime.QuadPart);
    return {};
}

OpenFolder::OpenFolder(bool followLinks)
    : m_system(std::make_unique<System>(followLinks)) {}

OpenFolder::~OpenFolder() = default;

std::error_code OpenFolder::open(const std::string& path, bool) {
    m_system->path = StringUtils::to_wide_string(path);
    m_system->folder = FileHandle(CreateFileW(m_system->path.c_str(), FILE_LIST_DIRECTORY, SHARE_ALL, nullptr,
                                              OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr));
    if (!m_system->folder.isValid() || !GetFileInformationByHandle(m_system->folder.get(), &m_system->data))
        return lastError();
    if ((m_system->data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
        return std::make_error_code(std::errc::not_a_directory);
    return {};
}

std::pair<VolumeId, FileId> OpenFolder::identity() const {
    const auto& data = m_system->data;
    return {data.dwVolumeSerialNumber, join(data.nFileIndexHigh, data.nFileIndexLow)};
}

bool OpenFolder::isVirtual() const { return false; }

bool OpenFolder::next(std::string& name, std::error_code& error) {
    error.clear();
    do {
        if (m_system->item && m_system->item->NextEntryOffset != 0) {
            const char* const item = reinterpret_cast<const char*>(m_system->item);
            m_system->item = reinterpret_cast<const FILE_ID_BOTH_DIR_INFO*>(item + m_system->item->NextEntryOffset);
        } else {
            auto& buffer = m_system->buffer;
            if (!GetFileInformationByHandleEx(m_system->folder.get(), FileIdBothDirectoryInfo, buffer.data(),
                                              static_cast<DWORD>(buffer.size() * sizeof(buffer[0])))) {
                if (GetLastError() != ERROR_NO_MORE_FILES)
                    error = lastError();
                return false;
            }
            m_system->item = reinterpret_cast<const FILE_ID_BOTH_DIR_INFO*>(buffer.data());
        }
    } while (m_system->name() == L"." || m_system->name() == L"..");
    name = StringUtils::to_utf8_string(std::wstring(m_system->name()));
    return true;
}

std::error_code OpenFolder::describe(Kind& kind, FileEntry& entry) const {
    kind = Kind::Other;
    const FILE_ID_BOTH_DIR_INFO& item = *m_system->item;
    if (m_system->isLink()) {
        if (!m_system->followLinks)
            return {};
        if (const std::error_code error = describeTarget(m_system->pathOfItem(), entry))
            return error;
    } else {
        entry.volumeId = m_system->data.dwVolumeSerialNumber;
        entry.fileId = static_cast<uint64_t>(item.FileId.QuadPart);
        entry.sizeLogical = static_cast<uint64_t>(item.EndOfFile.QuadPart);
        entry.sizeOnDisk = static_cast<uint64_t>(item.AllocationSize.QuadPart);
        entry.attributes = toAttributes(item.FileAttributes);
        entry.timestamps.creationTime = static_cast<uint64_t>(item.CreationTime.QuadPart);
        entry.timestamps.lastWriteTime = static_cast<uint64_t>(item.LastWriteTime.QuadPart);
        entry.timestamps.lastAccessTime = static_cast<uint64_t>(item.LastAccessTime.QuadPart);
        entry.timestamps.changeTime = static_cast<uint64_t>(item.ChangeTime.QuadPart);
    }
    kind = entry.attributes.directory ? Kind::Folder : Kind::File;
    return {};
}

FileHandle OpenFolder::openFile(std::error_code& error) const {
    FileHandle file(CreateFileW(m_system->pathOfItem().c_str(), GENERIC_READ, SHARE_ALL, nullptr, OPEN_EXISTING,
                                FILE_FLAG_SEQUENTIAL_SCAN, nullptr));
    error = file.isValid() ? std::error_code() : lastError();
    return file;
}

#endif // _WIN32
