#include "platform/util/trash.h"

#include "platform/util/files_system.h"
#include "platform/util/paths.h"

namespace fs = std::filesystem;

namespace platform {

std::error_code read_note(const fs::path& note, std::string& text) {
    constexpr std::size_t kLongest = 64 * 1024; // the longest path takes 12 KB
    Place place;
    InputFile file;
    std::size_t size = 0;
    std::error_code error = Place::open(note, place);
    if (!error)
        error = file.open(place);
    if (error)
        return error;
    text.resize(kLongest);
    error = file.read(text.data(), text.size(), size);
    text.resize(size);
    return error;
}

std::error_code write_note(const fs::path& note, std::string_view text) {
    LockedFile file;
    if (const std::error_code error = LockedFile::create(note, file))
        return error;
    const std::error_code error = file.append(text);
    if (error)
        remove_note(note);
    return error;
}

void remove_note(const fs::path& note) {
    Place place;
    if (!Place::open(note, place))
        discard(place);
}

bool restore_from_trash(const TrashEntry& entry, std::string* restored_path) {
    const fs::path trashed = path_from_utf8(entry.trashed_path);
    const fs::path original = path_from_utf8(entry.original_path);
    Place from;
    Place to;
    FileStatus status;
    if (original.empty() || Place::open(trashed, from) || from.look(status))
        return false;
    const std::vector<fs::path> created = missing_folders(original);
    std::error_code error;
    fs::create_directories(original.parent_path(), error);
    if (error || Place::open(original, to) || move_without_replacing(from, to)) {
        remove_empty_folders(created);
        return false;
    }
    remove_note(trash_note(trashed));
    if (restored_path)
        *restored_path = path_to_utf8(to.path());
    return true;
}

} // namespace platform
