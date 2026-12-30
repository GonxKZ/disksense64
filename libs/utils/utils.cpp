#include "utils.h"
#include <algorithm>
#include <cerrno>
#include <cstring>

#ifdef _WIN32
#include <windows.h>
#include <io.h>
#include <fcntl.h>
#else
#include <unistd.h>
#include <sys/stat.h>
#include <dirent.h>
#include <fcntl.h>
#include <sys/time.h>
#include <pwd.h>
#include <unistd.h>
#include <sys/mman.h>
#endif

// What a name can come after in a path
#ifdef _WIN32
static const char SEPARATORS[] = "/\\";
#else
static const char SEPARATORS[] = "/";
#endif

// FileUtils implementation
file_handle_t FileUtils::open_file(const std::string& path, bool read_only) {
#ifdef _WIN32
    std::wstring wpath = StringUtils::to_wide_string(path);
    DWORD access = read_only ? GENERIC_READ : (GENERIC_READ | GENERIC_WRITE);
    DWORD share = FILE_SHARE_READ | FILE_SHARE_WRITE;

    HANDLE handle = CreateFileW(wpath.c_str(), access, share, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle != INVALID_HANDLE_VALUE && GetFileType(handle) != FILE_TYPE_DISK) {
        CloseHandle(handle);
        return INVALID_FILE_HANDLE;
    }

    return handle;
#else
    // Without O_NONBLOCK, opening a pipe waits until somebody opens its other end
    const int fd = open(path.c_str(), (read_only ? O_RDONLY : O_RDWR) | O_CLOEXEC | O_NONBLOCK);
    struct stat st;
    if (fd != -1 && (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode))) {
        close(fd);
        return INVALID_FILE_HANDLE;
    }
    return fd;
#endif
}

void FileUtils::close_file(file_handle_t handle) {
    if (!is_valid_handle(handle)) {
        return;
    }
    
#ifdef _WIN32
    CloseHandle(handle);
#else
    close(handle);
#endif
}

bool FileUtils::is_valid_handle(file_handle_t handle) {
#ifdef _WIN32
    return handle != INVALID_HANDLE_VALUE && handle != nullptr;
#else
    return handle != -1;
#endif
}

uint64_t FileUtils::get_file_size(file_handle_t handle) {
    if (!is_valid_handle(handle)) {
        return 0;
    }
    
#ifdef _WIN32
    LARGE_INTEGER size;
    if (GetFileSizeEx(handle, &size)) {
        return static_cast<uint64_t>(size.QuadPart);
    }
#else
    struct stat st;
    if (fstat(handle, &st) == 0) {
        return static_cast<uint64_t>(st.st_size);
    }
#endif
    
    return 0;
}

size_t FileUtils::read_at(file_handle_t handle, void* buffer, size_t size, uint64_t offset, std::error_code& error) {
    error.clear();
    size_t done = 0;
    while (done < size) {
        char* target = static_cast<char*>(buffer) + done;
#ifdef _WIN32
        // Each call says where it reads, so the threads do not move the position for each other
        OVERLAPPED position{};
        position.Offset = static_cast<DWORD>(offset + done);
        position.OffsetHigh = static_cast<DWORD>((offset + done) >> 32);
        DWORD count = 0;
        if (!ReadFile(handle, target, static_cast<DWORD>(std::min<size_t>(size - done, 1 << 30)), &count, &position)) {
            const DWORD code = GetLastError();
            if (code != ERROR_HANDLE_EOF)
                error.assign(static_cast<int>(code), std::system_category());
            break;
        }
#else
        const ssize_t count = pread(handle, target, size - done, static_cast<off_t>(offset + done));
        if (count == -1) {
            if (errno == EINTR)
                continue;
            error.assign(errno, std::system_category());
            break;
        }
#endif
        if (count == 0)
            break;
        done += static_cast<size_t>(count);
    }
    return done;
}

bool FileUtils::read_file_data(file_handle_t handle, void* buffer, size_t size, uint64_t offset) {
    if (!is_valid_handle(handle) || !buffer || size == 0) {
        return false;
    }

    std::error_code error;
    return read_at(handle, buffer, size, offset, error) == size;
}

bool FileUtils::get_file_info(const std::string& path, file_info_t& info) {
#ifdef _WIN32
    std::wstring wpath = StringUtils::to_wide_string(path);
    WIN32_FILE_ATTRIBUTE_DATA attrs;
    if (!GetFileAttributesExW(wpath.c_str(), GetFileExInfoStandard, &attrs)) {
        return false;
    }

    info.name = path.substr(path.find_last_of(SEPARATORS) + 1);
    info.size = (static_cast<uint64_t>(attrs.nFileSizeHigh) << 32) | attrs.nFileSizeLow;
    info.is_directory = (attrs.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    info.creation_time = (static_cast<uint64_t>(attrs.ftCreationTime.dwHighDateTime) << 32) | attrs.ftCreationTime.dwLowDateTime;
    info.last_modified_time = (static_cast<uint64_t>(attrs.ftLastWriteTime.dwHighDateTime) << 32) | attrs.ftLastWriteTime.dwLowDateTime;
    info.last_access_time = (static_cast<uint64_t>(attrs.ftLastAccessTime.dwHighDateTime) << 32) | attrs.ftLastAccessTime.dwLowDateTime;
    info.attributes = attrs.dwFileAttributes;
#else
    struct statx data;
    if (statx(AT_FDCWD, path.c_str(), 0, STATX_BASIC_STATS | STATX_BTIME, &data) != 0) {
        return false;
    }

    info.name = path.substr(path.find_last_of(SEPARATORS) + 1);
    info.size = data.stx_size;
    info.is_directory = S_ISDIR(data.stx_mode);
    info.creation_time = (data.stx_mask & STATX_BTIME) != 0 ? static_cast<uint64_t>(data.stx_btime.tv_sec) : 0;
    info.last_modified_time = static_cast<uint64_t>(data.stx_mtime.tv_sec);
    info.last_access_time = static_cast<uint64_t>(data.stx_atime.tv_sec);
    info.permissions = data.stx_mode;
#endif
    
    return true;
}

std::vector<file_info_t> FileUtils::list_directory(const std::string& path, std::error_code* error) {
    std::vector<file_info_t> files;
    std::error_code problem;

#ifdef _WIN32
    std::wstring wpath = StringUtils::to_wide_string(path + "\\*");
    WIN32_FIND_DATAW findData;
    HANDLE hFind = FindFirstFileW(wpath.c_str(), &findData);
    
    if (hFind == INVALID_HANDLE_VALUE) {
        problem.assign(static_cast<int>(GetLastError()), std::system_category());
        if (error)
            *error = problem;
        return files;
    }

    do {
        if (wcscmp(findData.cFileName, L".") != 0 && wcscmp(findData.cFileName, L"..") != 0) {
            file_info_t info;
            info.name = StringUtils::to_utf8_string(findData.cFileName);
            info.size = (static_cast<uint64_t>(findData.nFileSizeHigh) << 32) | findData.nFileSizeLow;
            info.is_directory = (findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            info.creation_time = (static_cast<uint64_t>(findData.ftCreationTime.dwHighDateTime) << 32) | findData.ftCreationTime.dwLowDateTime;
            info.last_modified_time = (static_cast<uint64_t>(findData.ftLastWriteTime.dwHighDateTime) << 32) | findData.ftLastWriteTime.dwLowDateTime;
            info.last_access_time = (static_cast<uint64_t>(findData.ftLastAccessTime.dwHighDateTime) << 32) | findData.ftLastAccessTime.dwLowDateTime;
            info.attributes = findData.dwFileAttributes;
            files.push_back(info);
        }
    } while (FindNextFileW(hFind, &findData));
    if (GetLastError() != ERROR_NO_MORE_FILES)
        problem.assign(static_cast<int>(GetLastError()), std::system_category());

    FindClose(hFind);
#else
    DIR* dir = opendir(path.c_str());
    if (!dir) {
        problem.assign(errno, std::system_category());
        if (error)
            *error = problem;
        return files;
    }

    errno = 0; // readdir() does not touch it at the end of the folder
    while (const dirent* entry = readdir(dir)) {
        if (strcmp(entry->d_name, ".") != 0 && strcmp(entry->d_name, "..") != 0) {
            file_info_t info;
            if (!get_file_info(join_paths(path, entry->d_name), info)) {
                info.name = entry->d_name;
                info.error.assign(errno, std::system_category());
            }
            files.push_back(info);
        }
        errno = 0;
    }
    if (errno != 0)
        problem.assign(errno, std::system_category());

    closedir(dir);
#endif

    if (error)
        *error = problem;
    return files;
}

char FileUtils::get_path_separator() {
    return PATH_SEPARATOR;
}

std::string FileUtils::join_paths(const std::string& path1, const std::string& path2) {
    if (path1.empty()) return path2;
    if (path2.empty()) return path1;
    
    if (path1.back() == PATH_SEPARATOR) {
        return path1 + path2;
    }
    
    return path1 + PATH_SEPARATOR_STR + path2;
}

std::string FileUtils::get_file_extension(const std::string& path) {
    const size_t name = path.find_last_of(SEPARATORS) + 1;    // 0 if there are no folders
    const size_t letters = path.find_first_not_of('.', name); // .bashrc has no extension
    const size_t dot = path.rfind('.');
    return dot != std::string::npos && dot > letters ? path.substr(dot) : "";
}

std::string FileUtils::to_platform_path(const std::string& path) {
#ifdef _WIN32
    std::string result = path;
    std::replace(result.begin(), result.end(), '/', '\\');
    return result;
#else
    return path;
#endif
}

bool FileUtils::create_directory(const std::string& path) {
#ifdef _WIN32
    std::wstring wpath = StringUtils::to_wide_string(path);
    return CreateDirectoryW(wpath.c_str(), nullptr);
#else
    return mkdir(path.c_str(), 0755) == 0;
#endif
}

file_handle_t FileUtils::create_mapped_file(const std::string& path, size_t size) {
#ifdef _WIN32
    std::wstring wpath = StringUtils::to_wide_string(path);
    HANDLE hFile = CreateFileW(wpath.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                               FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) {
        return INVALID_FILE_HANDLE;
    }

    LARGE_INTEGER liSize;
    liSize.QuadPart = size;
    if (!SetFilePointerEx(hFile, liSize, nullptr, FILE_BEGIN) || !SetEndOfFile(hFile)) {
        CloseHandle(hFile);
        return INVALID_FILE_HANDLE;
    }

    return hFile;
#else
    int fd = open(path.c_str(), O_RDWR | O_CREAT | O_EXCL | O_CLOEXEC, 0644);
    if (fd == -1) {
        return -1;
    }

    if (ftruncate(fd, static_cast<off_t>(size)) == -1) {
        close(fd);
        return -1;
    }

    return fd;
#endif
}

void* FileUtils::map_view_of_file(file_handle_t handle, size_t size) {
#ifdef _WIN32
    HANDLE hMapping = CreateFileMapping(handle, nullptr, PAGE_READWRITE, 0, 0, nullptr);
    if (!hMapping) {
        return nullptr;
    }

    void* view = MapViewOfFile(hMapping, FILE_MAP_READ | FILE_MAP_WRITE, 0, 0, size);
    CloseHandle(hMapping);
    return view;
#else
    void* view = mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_SHARED, handle, 0);
    if (view == MAP_FAILED) {
        return nullptr;
    }
    return view;
#endif
}

void FileUtils::unmap_view_of_file(void* view, size_t size) {
#ifdef _WIN32
    (void)size; // Windows remembers it
    UnmapViewOfFile(view);
#else
    munmap(view, size);
#endif
}

// StringUtils implementation
#ifdef _WIN32
std::wstring StringUtils::to_wide_string(const std::string& str) {
    if (str.empty()) return std::wstring();
    
    int size_needed = MultiByteToWideChar(CP_UTF8, 0, &str[0], (int)str.size(), NULL, 0);
    std::wstring wstr(size_needed, 0);
    MultiByteToWideChar(CP_UTF8, 0, &str[0], (int)str.size(), &wstr[0], size_needed);
    return wstr;
}

std::string StringUtils::to_utf8_string(const std::wstring& wstr) {
    if (wstr.empty()) return std::string();
    
    int size_needed = WideCharToMultiByte(CP_UTF8, 0, &wstr[0], (int)wstr.size(), NULL, 0, NULL, NULL);
    std::string str(size_needed, 0);
    WideCharToMultiByte(CP_UTF8, 0, &wstr[0], (int)wstr.size(), &str[0], size_needed, NULL, NULL);
    return str;
}
#endif

bool StringUtils::iequals(const std::string& a, const std::string& b) { return to_lower(a) == to_lower(b); }

std::string StringUtils::to_lower(const std::string& str) {
    std::string result = str;
    for (size_t i = 0; i < str.size(); ++i) {
        const auto byte = static_cast<unsigned char>(str[i]);
        const auto previous = static_cast<unsigned char>(i > 0 ? str[i - 1] : 0);
        // From À to Þ they are C3 80 to C3 9E, and the small ones are 32 places after. In the middle, C3 97 is a ×
        const bool accented = previous == 0xC3 && byte >= 0x80 && byte <= 0x9E && byte != 0x97;
        if (accented || (byte >= 'A' && byte <= 'Z'))
            result[i] = static_cast<char>(byte + 0x20);
    }
    return result;
}

std::vector<std::string> StringUtils::split(const std::string& str, char delimiter) {
    std::vector<std::string> tokens;
    std::string token;
    
    for (char c : str) {
        if (c == delimiter) {
            tokens.push_back(token);
            token.clear();
        } else {
            token += c;
        }
    }
    
    tokens.push_back(token);
    return tokens;
}

std::string StringUtils::printable(std::string text) {
    for (size_t i = 0; i < text.size(); ++i) {
        const auto byte = static_cast<unsigned char>(text[i]);
        const auto next = static_cast<unsigned char>(i + 1 < text.size() ? text[i + 1] : 0);
        if (byte < 0x20 || byte == 0x7F)
            text[i] = '?';
        else if (byte == 0xC2 && next >= 0x80 && next < 0xA0) // U+0080 to U+009F
            text.replace(i, 2, "?");
    }
    return text;
}

// TimeUtils implementation
uint64_t TimeUtils::get_current_time_ms() {
#ifdef _WIN32
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    uint64_t time = (static_cast<uint64_t>(ft.dwHighDateTime) << 32) | ft.dwLowDateTime;
    return time / 10000; // Convert from 100ns intervals to milliseconds
#else
    struct timeval tv;
    gettimeofday(&tv, nullptr);
    return static_cast<uint64_t>(tv.tv_sec) * 1000 + tv.tv_usec / 1000;
#endif
}

uint64_t TimeUtils::file_time_to_ms(uint64_t file_time) {
#ifdef _WIN32
    return file_time / 10000; // Convert from 100ns intervals to milliseconds
#else
    return file_time * 1000; // Convert from seconds to milliseconds
#endif
}

uint64_t TimeUtils::time_diff_ms(uint64_t start, uint64_t end) {
    return end > start ? end - start : 0;
}

// SystemUtils implementation
unsigned int SystemUtils::get_cpu_cores() {
#ifdef _WIN32
    SYSTEM_INFO sysinfo;
    GetSystemInfo(&sysinfo);
    return sysinfo.dwNumberOfProcessors;
#else
    return sysconf(_SC_NPROCESSORS_ONLN);
#endif
}

uint64_t SystemUtils::get_available_memory() {
#ifdef _WIN32
    MEMORYSTATUSEX memInfo;
    memInfo.dwLength = sizeof(MEMORYSTATUSEX);
    GlobalMemoryStatusEx(&memInfo);
    return memInfo.ullAvailPhys;
#else
    long pages = sysconf(_SC_AVPHYS_PAGES);
    long page_size = sysconf(_SC_PAGE_SIZE);
    return static_cast<uint64_t>(pages) * static_cast<uint64_t>(page_size);
#endif
}

uint64_t SystemUtils::get_total_memory() {
#ifdef _WIN32
    MEMORYSTATUSEX memInfo;
    memInfo.dwLength = sizeof(MEMORYSTATUSEX);
    GlobalMemoryStatusEx(&memInfo);
    return memInfo.ullTotalPhys;
#else
    long pages = sysconf(_SC_PHYS_PAGES);
    long page_size = sysconf(_SC_PAGE_SIZE);
    return static_cast<uint64_t>(pages) * static_cast<uint64_t>(page_size);
#endif
}

size_t SystemUtils::get_page_size() {
#ifdef _WIN32
    SYSTEM_INFO sysinfo;
    GetSystemInfo(&sysinfo);
    return sysinfo.dwPageSize;
#else
    return sysconf(_SC_PAGE_SIZE);
#endif
}

bool SystemUtils::is_elevated() {
#ifdef _WIN32
    BOOL isElevated = FALSE;
    HANDLE hToken = nullptr;
    
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &hToken)) {
        TOKEN_ELEVATION elevation;
        DWORD cbSize = sizeof(TOKEN_ELEVATION);
        
        if (GetTokenInformation(hToken, TokenElevation, &elevation, sizeof(elevation), &cbSize)) {
            isElevated = elevation.TokenIsElevated;
        }
        
        CloseHandle(hToken);
    }
    
    return isElevated;
#else
    return geteuid() == 0;
#endif
}