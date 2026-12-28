#include "secure_delete.h"
#include <filesystem>
#include <random>
#include <cerrno>
#include <cstring>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#include <io.h>
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif
#include "core/safety/safety.h"

static bool overwrite_fd(
#ifdef _WIN32
    HANDLE hFile, LONGLONG size,
#else
    int fd, off_t size,
#endif
    const SecureDeleteOptions& opts) {
    if (size <= 0)
        return true;
    const size_t bufSize = 1024 * 1024;
    std::vector<unsigned char> buf(bufSize, 0);
    std::random_device rd;
    std::mt19937 rng(rd());
    std::uniform_int_distribution<int> dist(0, 255);
    for (int pass = 0; pass < opts.passes; ++pass) {
        if (opts.useRandom) {
            for (size_t i = 0; i < bufSize; ++i)
                buf[i] = static_cast<unsigned char>(dist(rng));
        } else {
            memset(buf.data(), 0, bufSize);
        }
#ifdef _WIN32
        LARGE_INTEGER pos;
        pos.QuadPart = 0;
        if (!SetFilePointerEx(hFile, pos, nullptr, FILE_BEGIN))
            return false;
#else
        if (lseek(fd, 0, SEEK_SET) < 0)
            return false;
#endif
#ifdef _WIN32
        LONGLONG remaining = size;
#else
        off_t remaining = size;
#endif
        while (remaining > 0) {
#ifdef _WIN32
            size_t toWrite = (size_t)(remaining > (LONGLONG)bufSize ? bufSize : (size_t)remaining);
#else
            size_t toWrite = (size_t)(remaining > (off_t)bufSize ? bufSize : (size_t)remaining);
#endif
#ifdef _WIN32
            DWORD written = 0;
            if (!WriteFile(hFile, buf.data(), (DWORD)toWrite, &written, nullptr))
                return false;
            if (written == 0)
                return false;
            remaining -= written;
#else
            ssize_t w = write(fd, buf.data(), toWrite);
            if (w <= 0)
                return false;
            remaining -= w;
#endif
        }
#ifdef _WIN32
        if (!FlushFileBuffers(hFile))
            return false;
#else
        fsync(fd);
#endif
    }
    if (opts.verify) {
#ifdef _WIN32
        LARGE_INTEGER pos;
        pos.QuadPart = 0;
        if (!SetFilePointerEx(hFile, pos, nullptr, FILE_BEGIN))
            return false;
        LONGLONG remaining = size;
#else
        if (lseek(fd, 0, SEEK_SET) < 0)
            return false;
        off_t remaining = size;
#endif
        while (remaining > 0) {
#ifdef _WIN32
            size_t toRead = (size_t)(remaining > (LONGLONG)bufSize ? bufSize : (size_t)remaining);
#else
            size_t toRead = (size_t)(remaining > (off_t)bufSize ? bufSize : (size_t)remaining);
#endif
#ifdef _WIN32
            DWORD readBytes = 0;
            if (!ReadFile(hFile, buf.data(), (DWORD)toRead, &readBytes, nullptr))
                return false;
            if (readBytes == 0)
                return false;
            remaining -= readBytes;
#else
            ssize_t r = read(fd, buf.data(), toRead);
            if (r <= 0)
                return false;
            remaining -= r;
#endif
        }
    }
    return true;
}

bool secure_delete_file(const std::string& path, const SecureDeleteOptions& opts, std::string* error) {
    // Hard safety gate: do not delete files unless explicitly permitted.
    if (!safety::deletion_allowed()) {
        if (error)
            *error = "Deletion disabled by Safety Mode";
        return false;
    }
    std::error_code ec;
    if (!std::filesystem::exists(path, ec)) {
        if (error)
            *error = "File not found";
        return false;
    }
#ifdef _WIN32
    std::wstring wpath(path.begin(), path.end());
    HANDLE h = CreateFileW(wpath.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        if (error)
            *error = "open failed";
        return false;
    }
    LARGE_INTEGER sz;
    sz.QuadPart = 0;
    GetFileSizeEx(h, &sz);
    bool ok = overwrite_fd(h, sz.QuadPart, opts);
    if (!ok) {
        CloseHandle(h);
        if (error)
            *error = "overwrite failed";
        return false;
    }
    LARGE_INTEGER zero;
    zero.QuadPart = 0;
    SetFilePointerEx(h, zero, nullptr, FILE_BEGIN);
    SetEndOfFile(h);
    FlushFileBuffers(h);
    CloseHandle(h);
    BOOL delOk = DeleteFileW(wpath.c_str());
    if (!delOk) {
        if (error)
            *error = "DeleteFile failed";
        return false;
    }
    return true;
#else
    struct stat st;
    if (stat(path.c_str(), &st) != 0 || !S_ISREG(st.st_mode)) {
        if (error)
            *error = "Not a regular file";
        return false;
    }
    int fd = open(path.c_str(), O_RDWR);
    if (fd < 0) {
        if (error)
            *error = std::string("open failed: ") + strerror(errno);
        return false;
    }
    bool ok = overwrite_fd(fd, st.st_size, opts);
    close(fd);
    if (!ok) {
        if (error)
            *error = "overwrite failed";
        return false;
    }
    // Truncate then unlink
    int fd2 = open(path.c_str(), O_WRONLY);
    if (fd2 >= 0) {
        if (ftruncate(fd2, 0) == 0)
            fsync(fd2);
        close(fd2);
    }
    if (unlink(path.c_str()) != 0) {
        if (error)
            *error = std::string("unlink failed: ") + strerror(errno);
        return false;
    }
    return true;
#endif
}
