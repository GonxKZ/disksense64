#ifndef PLATFORM_UTIL_FILES_SYSTEM_H
#define PLATFORM_UTIL_FILES_SYSTEM_H

// What files.cpp and the files of each system ask of each other. Nobody else needs it.

#include "platform/util/files.h"

namespace platform {

// `path` changes to the real path of the folder, without links.
std::error_code open_folder(std::filesystem::path& path, std::shared_ptr<const OpenFolder>& folder);

// std::errc::not_supported if the disk does not know how to do it
std::error_code exchange_in_one_step(const Place& one, const Place& other);

// Whether that name belongs now to that file, however much somebody has written in it
bool is_file(const Place& place, const FileIdentity& file);
bool are_same_file(const Place& one, const Place& other);

std::error_code read_link(const Place& link, std::filesystem::path& target);

// A normal file that is open to read it. Links, folders, pipes and the like are an error.
class InputFile {
public:
    InputFile();
    ~InputFile();
    InputFile(const InputFile&) = delete;
    InputFile& operator=(const InputFile&) = delete;

    std::error_code open(const Place& place);
    // Fills the block unless the file ends before
    std::error_code read(char* block, std::size_t size, std::size_t& read);

private:
    struct State;
    std::unique_ptr<State> m_state;
};

} // namespace platform

#endif // PLATFORM_UTIL_FILES_SYSTEM_H
