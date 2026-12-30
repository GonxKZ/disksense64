#ifndef PLATFORM_UTIL_TRASH_H
#define PLATFORM_UTIL_TRASH_H

#include "platform/util/files.h"

#include <filesystem>
#include <set>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

// The trash of the system. In Linux it follows the specification of FreeDesktop, so the file manager shows and restores
// what these functions send, and the other way round: https://specifications.freedesktop.org/trash/latest/
// In Windows it is the recycle bin. Nothing here replaces a file.
//
// The paths in std::string are the bytes of the system in Linux and UTF-8 in Windows.

namespace platform {

// Sends a file, a link or a folder to the trash of its disk. If it returns false, it is still where it was.
bool move_to_trash(const std::string& path, std::string* trashed_path = nullptr);

struct TrashEntry {
    std::string trashed_path;
    std::string original_path; // empty if the trash does not say it, or if it cannot be trusted
    std::string deletion_date;
};

// What there is in the trash of the home and in those of the other disks.
std::vector<TrashEntry> list_trash();

// Puts it back, and creates its folder again if necessary. If there is something in that place, or it cannot be done
// for any other reason, it returns false and everything stays as it was.
bool restore_from_trash(const TrashEntry& entry, std::string* restored_path = nullptr);

// The pieces of the functions above, for core/actions, which writes in its journal what happens between them.

// Whether something is in the trash, or is the trash itself.
bool is_in_trash(const Place& place);

// The note that says where something in the trash comes from. It does not check that it exists.
std::filesystem::path trash_note(const std::filesystem::path& trashed);
std::error_code read_note(const std::filesystem::path& note, std::string& text);
// std::errc::file_exists if there is one. If it cannot be written whole, it leaves none.
std::error_code write_note(const std::filesystem::path& note, std::string_view text);
void remove_note(const std::filesystem::path& note);

#ifdef _WIN32
// Windows chooses where it goes and does it all at once.
std::error_code recycle(const Place& place, std::filesystem::path& trashed);
#else
struct TrashPlace {
    std::filesystem::path file; // where to move it, once its note is written
    std::string note;           // what the note has to say
};

// Chooses a place in the trash that is free and is not in `promised`. It is in the disk of the file if that disk has a
// trash or admits one, and otherwise in the home. It creates the folders of the trash, unless `simulate` is true.
// std::errc::not_supported if neither HOME nor XDG_DATA_HOME say where the home is: then there is no trash.
std::error_code choose_in_trash(const Place& place, const std::set<std::filesystem::path>& promised, bool simulate,
                                TrashPlace& chosen);
#endif

} // namespace platform

#endif // PLATFORM_UTIL_TRASH_H
