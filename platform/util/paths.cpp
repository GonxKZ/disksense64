#include "paths.h"

#ifdef _WIN32
#include <windows.h>
#include <knownfolders.h>
#include <shlobj.h>
#else
#include <pwd.h>
#include <unistd.h>
#include <cstdlib>
#endif

namespace platform {

#ifdef _WIN32

std::filesystem::path data_folder() {
    std::filesystem::path folder;
    PWSTR base = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &base)))
        folder = std::filesystem::path(base) / "DiskSense64";
    CoTaskMemFree(base);
    return folder;
}

std::string path_to_utf8(const std::filesystem::path& path) {
    const std::u8string text = path.u8string();
    return {text.begin(), text.end()};
}

std::filesystem::path path_from_utf8(const std::string& text) { return std::u8string(text.begin(), text.end()); }

#else

static std::filesystem::path home_folder() {
    if (const char* home = std::getenv("HOME"); home && *home)
        return home;
    const passwd* user = getpwuid(getuid());
    return user ? user->pw_dir : "";
}

std::filesystem::path data_folder() {
    // The XDG specification says that a relative path has to be ignored
    if (const char* data = std::getenv("XDG_DATA_HOME"); data && *data == '/')
        return std::filesystem::path(data) / "disksense64";
    const std::filesystem::path home = home_folder();
    return home.is_absolute() ? home / ".local/share/disksense64" : std::filesystem::path();
}

std::string path_to_utf8(const std::filesystem::path& path) { return path.string(); }

std::filesystem::path path_from_utf8(const std::string& text) { return text; }

#endif

} // namespace platform
