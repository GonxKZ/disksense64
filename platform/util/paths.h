#ifndef PLATFORM_UTIL_PATHS_H
#define PLATFORM_UTIL_PATHS_H

#include <filesystem>

namespace platform {

// Where both programs keep their data: disksense64 in $XDG_DATA_HOME, which is ~/.local/share if nobody says
// otherwise, or DiskSense64 in the local application data of Windows. It does not create the folder. The path is
// empty when the system does not say where the home of the person is.
std::filesystem::path data_folder();

} // namespace platform

#endif // PLATFORM_UTIL_PATHS_H
