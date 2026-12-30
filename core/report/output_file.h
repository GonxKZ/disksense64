#ifndef CORE_REPORT_OUTPUT_FILE_H
#define CORE_REPORT_OUTPUT_FILE_H

#include <cstdio>
#include <filesystem>
#include <ostream>
#include <streambuf>
#include <system_error>

namespace report {

// A file that takes its place when it is whole. Until commit(), it is another file in the same folder, so a full disk
// or a program that is closed halfway never leave half a report or destroy the one that was there.
//
//   report::OutputFile file(destination);
//   file.stream() << "text";
//   if (const std::error_code error = file.commit()) ...
//
// A device or a pipe has no "whole": what is written to it goes straight there.
class OutputFile {
public:
    explicit OutputFile(const std::filesystem::path& destination);
    // Without commit(), it leaves everything as it was
    ~OutputFile();
    OutputFile(const OutputFile&) = delete;
    OutputFile& operator=(const OutputFile&) = delete;

    std::ostream& stream() { return m_stream; }

    // Puts the file in its place. If something has failed since it was opened, it does not, and gives the reason.
    [[nodiscard]] std::error_code commit();

private:
    // std::ofstream only says that it could not write. This remembers why.
    class Buffer : public std::streambuf {
    public:
        // With a mode, such as 0600, it creates the file, which cannot take the place of any other. Without it, the
        // file has to be there already, and is not emptied
        void open(const std::filesystem::path& path, int mode = 0);
        void close();

        std::error_code error;

    protected:
        int_type overflow(int_type character) override;
        std::streamsize xsputn(const char* text, std::streamsize size) override;
        int sync() override;

    private:
        void check(bool well);

        std::FILE* m_file = nullptr;
    };

    std::filesystem::path m_destination;
    std::filesystem::file_status m_before; // what there was in the destination
    std::filesystem::path m_temporary;     // empty if there is none
    Buffer m_buffer;
    std::ostream m_stream;
};

} // namespace report

#endif // CORE_REPORT_OUTPUT_FILE_H
