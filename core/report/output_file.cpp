#include "output_file.h"

#include <cerrno>
#include <random>

#ifndef _WIN32
#include <fcntl.h>
#endif

namespace fs = std::filesystem;

namespace report {

void OutputFile::Buffer::check(bool well) {
    if (!well && !error)
        error.assign(errno, std::generic_category());
}

void OutputFile::Buffer::open(const fs::path& path, int mode) {
    const bool isNew = mode != 0;
#ifdef _WIN32
    m_file = _wfopen(path.c_str(), isNew ? L"wb" : L"r+b");
#else
    // fopen() would also take a file or a link that somebody else has left there, and let everybody change the new one
    // unless the umask of the person says otherwise
    const int descriptor = ::open(path.c_str(), O_WRONLY | O_CLOEXEC | (isNew ? O_CREAT | O_EXCL : 0), mode);
    m_file = descriptor < 0 ? nullptr : ::fdopen(descriptor, "wb");
#endif
    check(m_file != nullptr);
}

void OutputFile::Buffer::close() {
    if (m_file != nullptr)
        check(std::fclose(m_file) == 0);
    m_file = nullptr;
}

OutputFile::Buffer::int_type OutputFile::Buffer::overflow(int_type character) {
    if (traits_type::eq_int_type(character, traits_type::eof()))
        return traits_type::not_eof(character);
    const char byte = traits_type::to_char_type(character);
    return xsputn(&byte, 1) == 1 ? character : traits_type::eof();
}

std::streamsize OutputFile::Buffer::xsputn(const char* text, std::streamsize size) {
    if (m_file == nullptr)
        return 0;
    const size_t written = std::fwrite(text, 1, static_cast<size_t>(size), m_file);
    check(written == static_cast<size_t>(size));
    return static_cast<std::streamsize>(written);
}

int OutputFile::Buffer::sync() {
    if (m_file == nullptr)
        return -1;
    const bool well = std::fflush(m_file) == 0;
    check(well);
    return well ? 0 : -1;
}

OutputFile::OutputFile(const fs::path& destination)
    : m_destination(destination)
    , m_stream(&m_buffer) {
    std::error_code error;
    m_before = fs::status(destination, error);
    if (m_before.type() == fs::file_type::none) { // nobody knows what is there, as with a link to itself
        m_buffer.error = error;
        return;
    }
    if (fs::exists(m_before)) {
        m_buffer.open(destination);
        if (m_buffer.error || !fs::is_regular_file(m_before))
            return;
        // It was only to know whether the person can change this file. To rename over it, its folder is enough
        m_buffer.close();
    }

    // A link stays, and what changes is the file that it points to, although it does not exist yet
    while (fs::is_symlink(fs::symlink_status(m_destination, error)))
        m_destination = m_destination.parent_path() / fs::read_symlink(m_destination, error);

    const fs::path temporary =
        m_destination.parent_path() / (".disksense-" + std::to_string(std::random_device()()) + ".part");
    // The old file could be private. Until the new one has its permissions, nobody else reads what is in it
    m_buffer.open(temporary, fs::exists(m_before) ? 0600 : 0644);
    if (!m_buffer.error)
        m_temporary = temporary;
}

OutputFile::~OutputFile() {
    m_buffer.close();
    std::error_code ignored;
    if (!m_temporary.empty())
        fs::remove(m_temporary, ignored);
}

std::error_code OutputFile::commit() {
    m_buffer.close();
    if (!m_buffer.error && !m_temporary.empty()) {
        if (fs::exists(m_before))
            fs::permissions(m_temporary, m_before.permissions(), m_buffer.error);
        if (!m_buffer.error)
            fs::rename(m_temporary, m_destination, m_buffer.error);
        if (!m_buffer.error)
            m_temporary.clear();
    }
    return m_buffer.error;
}

} // namespace report
