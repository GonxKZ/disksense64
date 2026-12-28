#ifndef PLATFORM_UTIL_PATHS_H
#define PLATFORM_UTIL_PATHS_H

#include <filesystem>
#include <string>

namespace platform {

// Where both programs keep their data: disksense64 in $XDG_DATA_HOME, which is ~/.local/share if nobody says
// otherwise, or DiskSense64 in the local application data of Windows. It does not create the folder. The path is
// empty when the system does not say where the home of the person is.
std::filesystem::path data_folder();

// The paths that go in a std::string: the bytes of the system in Linux and UTF-8 in Windows.
std::string path_to_utf8(const std::filesystem::path& path);
std::filesystem::path path_from_utf8(const std::string& text);

} // namespace platform

#endif // PLATFORM_UTIL_PATHS_H
