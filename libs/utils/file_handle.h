#ifndef LIBS_UTILS_FILE_HANDLE_H
#define LIBS_UTILS_FILE_HANDLE_H

#include "libs/utils/utils.h"

// An open file that closes itself
class FileHandle {
public:
    explicit FileHandle(file_handle_t handle = INVALID_FILE_HANDLE)
        : m_handle(handle) {}
    ~FileHandle() { close(); }

    FileHandle(FileHandle&& other) noexcept
        : m_handle(other.release()) {}
    FileHandle& operator=(FileHandle&& other) noexcept {
        if (this != &other) {
            close();
            m_handle = other.release();
        }
        return *this;
    }

    FileHandle(const FileHandle&) = delete;
    FileHandle& operator=(const FileHandle&) = delete;

    file_handle_t get() const { return m_handle; }

    bool isValid() const { return m_handle != INVALID_FILE_HANDLE; }

    // From here on it is up to the caller to close it
    file_handle_t release() {
        const file_handle_t handle = m_handle;
        m_handle = INVALID_FILE_HANDLE;
        return handle;
    }

    void close() { FileUtils::close_file(release()); }

private:
    file_handle_t m_handle;
};

#endif // LIBS_UTILS_FILE_HANDLE_H
