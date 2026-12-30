#ifndef _WIN32

#include "platform/util/trash_linux.h"

#include "platform/util/files_system.h"

#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <set>
#include <sstream>
#include <string_view>
#include <utility>

#include <sys/stat.h>
#include <unistd.h>

namespace fs = std::filesystem;

namespace platform {

static const char* const kNoteExtension = ".trashinfo";
static const char* const kNoteTitle = "[Trash Info]";

// Where the home trash is. Without a home there is no trash: guessing another one could reach that of somebody else.
static fs::path data_home() {
    // The XDG specification says that a relative path has to be ignored
    if (const char* data = std::getenv("XDG_DATA_HOME"); data && *data == '/')
        return data;
    if (const char* home = std::getenv("HOME"); home && *home == '/')
        return fs::path(home) / ".local/share";
    return {};
}

static bool contains(const fs::path& folder, const fs::path& path) {
    return std::mismatch(folder.begin(), folder.end(), path.begin(), path.end()).first == folder.end();
}

// In /proc/self/mountinfo a space is \040
static std::string unescape_octal(const std::string& text) {
    const auto is_digit = [&](std::size_t i) { return i < text.size() && text[i] >= '0' && text[i] <= '7'; };
    std::string plain;
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\\' && is_digit(i + 1) && is_digit(i + 2) && is_digit(i + 3)) {
            plain += static_cast<char>((text[i + 1] - '0') * 64 + (text[i + 2] - '0') * 8 + (text[i + 3] - '0'));
            i += 3;
        } else {
            plain += text[i];
        }
    }
    return plain;
}

static std::vector<fs::path> mount_points() {
    std::vector<fs::path> points;
    std::ifstream mounts("/proc/self/mountinfo");
    std::string line;
    while (std::getline(mounts, line)) {
        // 36 35 98:0 /root /mnt/usb rw,noatime master:1 - ext3 /dev/sdb1 rw
        std::istringstream fields(line);
        std::string skipped;
        std::string point;
        fields >> skipped >> skipped >> skipped >> skipped >> point;
        // Looking inside one of these would mount the disk
        if (line.find(" - autofs ") == std::string::npos && !point.empty())
            points.emplace_back(unescape_octal(point));
    }
    return points;
}

// The folder where the disk of another folder is mounted
static fs::path top_of(const fs::path& folder) {
    fs::path top = "/";
    for (const fs::path& point : mount_points()) {
        if (contains(point, folder) && point.native().size() > top.native().size())
            top = point;
    }
    return top;
}

// A folder and not a link, so nobody can lead the files somewhere else, and of this person, so nobody else sees them
static bool is_own_folder(const fs::path& path, uid_t person) {
    struct stat status{};
    return ::lstat(path.c_str(), &status) == 0 && S_ISDIR(status.st_mode) && status.st_uid == person;
}

std::vector<TrashFolder> trash_folders_at(const fs::path& top, uid_t person, bool create) {
    const std::string id = std::to_string(person);
    std::vector<fs::path> candidates;
    // The administrator can prepare one for everybody. If it is not as the specification says, it must not be used.
    struct stat shared{};
    if (::lstat((top / ".Trash").c_str(), &shared) == 0 && S_ISDIR(shared.st_mode) && (shared.st_mode & S_ISVTX))
        candidates.push_back(top / ".Trash" / id);
    candidates.push_back(top / (".Trash-" + id));

    std::vector<TrashFolder> folders;
    for (const fs::path& candidate : candidates) {
        if (create)
            ::mkdir(candidate.c_str(), 0700); // whether it was there or not, what matters is how it is now
        if (is_own_folder(candidate, person))
            folders.push_back({candidate, top, false});
    }
    return folders;
}

static TrashFolder home_trash() {
    const fs::path data = data_home();
    return {data.empty() ? data : data / "Trash", data, true};
}

// RFC 2396, except the slashes, as the other programs do
static std::string escape(const std::string& path) {
    static const char digits[] = "0123456789ABCDEF";
    std::string escaped;
    for (const char c : path) {
        const auto byte = static_cast<unsigned char>(c);
        if (byte < 0x80 && (std::isalnum(byte) || std::string_view("/-._~").find(c) != std::string_view::npos)) {
            escaped += c;
        } else {
            escaped += '%';
            escaped += digits[byte / 16];
            escaped += digits[byte % 16];
        }
    }
    return escaped;
}

static std::string unescape(const std::string& text) {
    const auto digit = [&](std::size_t i) {
        return i < text.size() && std::isxdigit(static_cast<unsigned char>(text[i]));
    };
    std::string plain;
    for (std::size_t i = 0; i < text.size(); ++i) {
        // The old versions of this program did not escape anything, so there can be a % on its own
        if (text[i] == '%' && digit(i + 1) && digit(i + 2)) {
            plain += static_cast<char>(std::stoi(text.substr(i + 1, 2), nullptr, 16));
            i += 2;
        } else {
            plain += text[i];
        }
    }
    return plain;
}

static std::string local_time() {
    const std::time_t now = std::time(nullptr);
    std::tm parts{};
    ::localtime_r(&now, &parts);
    char text[32];
    return {text, std::strftime(text, sizeof(text), "%Y-%m-%dT%H:%M:%S", &parts)};
}

fs::path trash_note(const fs::path& trashed) {
    return trashed.parent_path().parent_path() / "info" / (trashed.filename().string() + kNoteExtension);
}

// What a note says, if it can be trusted. A disk that comes from somebody else must not decide that a file goes
// anywhere but to that disk.
static fs::path origin_of(const TrashFolder& trash, const std::string& written) {
    const fs::path path = unescape(written);
    const bool goes_up = std::find(path.begin(), path.end(), "..") != path.end();
    if (path.empty() || goes_up || path.native().find('\0') != std::string::npos)
        return {};
    const fs::path origin = (trash.base / path).lexically_normal();
    if (!origin.has_filename())
        return {};
    // A link in that disk could lead out of it as well
    std::error_code error;
    if (!trash.home && (!contains(trash.base, fs::weakly_canonical(origin.parent_path(), error)) || error))
        return {};
    return origin;
}

static void read_origin(const TrashFolder& trash, TrashEntry& entry) {
    std::string note;
    if (read_note(trash_note(entry.trashed_path), note))
        return;
    std::istringstream lines(note);
    std::string line;
    if (!std::getline(lines, line) || line != kNoteTitle)
        return;
    std::string path;
    std::string date;
    // If one of them is repeated, the first one counts
    while (std::getline(lines, line)) {
        if (path.empty() && line.starts_with("Path="))
            path = line.substr(5);
        else if (date.empty() && line.starts_with("DeletionDate="))
            date = line.substr(13);
    }
    entry.original_path = origin_of(trash, path).string();
    // It will be shown on a screen or in a terminal
    if (date.size() < 32 && date.find_first_not_of("0123456789-:T") == std::string::npos)
        entry.deletion_date = date;
}

std::vector<TrashEntry> entries_of(const TrashFolder& trash) {
    std::vector<TrashEntry> entries;
    std::error_code error;
    for (fs::directory_iterator file(trash.path / "files", error); !error && file != fs::directory_iterator();
         file.increment(error)) {
        TrashEntry entry;
        entry.trashed_path = file->path().string();
        read_origin(trash, entry);
        entries.push_back(std::move(entry));
    }
    return entries;
}

std::vector<TrashEntry> list_trash() {
    std::vector<TrashFolder> folders;
    if (const TrashFolder home = home_trash(); !home.path.empty())
        folders.push_back(home);
    for (const fs::path& point : mount_points()) {
        for (TrashFolder& folder : trash_folders_at(point, ::getuid(), false))
            folders.push_back(std::move(folder));
    }

    std::vector<TrashEntry> entries;
    std::set<std::pair<dev_t, ino_t>> seen; // a disk can be mounted in several places
    for (const TrashFolder& folder : folders) {
        struct stat status{};
        if (::stat(folder.path.c_str(), &status) != 0 || !seen.emplace(status.st_dev, status.st_ino).second)
            continue;
        for (TrashEntry& entry : entries_of(folder))
            entries.push_back(std::move(entry));
    }
    return entries;
}

bool is_in_trash(const Place& place) {
    const fs::path path = place.path();
    // The one of the home is wherever the person has it, maybe behind a link
    const fs::path home = home_trash().path;
    Place inside;
    if (!home.empty() && !Place::open(home / "files", inside) && contains(inside.path().parent_path(), path))
        return true;
    // Those of the other disks always have these names
    const std::string id = std::to_string(::getuid());
    const std::string folders = path.string() + "/";
    return folders.find("/.Trash-" + id + "/") != std::string::npos ||
           folders.find("/.Trash/" + id + "/") != std::string::npos;
}

// A free name in one of the folders of the trash
static std::error_code choose_in(const TrashFolder& trash, const fs::path& original, const std::set<fs::path>& promised,
                                 bool simulate, TrashPlace& chosen) {
    for (const char* folder : {"files", "info"}) {
        if (const std::error_code error = simulate ? std::error_code() : create_private_folder(trash.path / folder))
            return error;
    }
    std::string mark;
    bool taken = true;
    while (taken) {
        const fs::path name = marked_name(original.filename(), mark, std::string_view(kNoteExtension).size());
        mark = "." + random_mark().substr(0, 8);
        chosen.file = trash.path / "files" / name;
        FileStatus status;
        taken = promised.contains(chosen.file) || !look_at(chosen.file, status) ||
                !look_at(trash_note(chosen.file), status);
    }
    const fs::path path = trash.home ? original : original.lexically_relative(trash.base);
    chosen.note = std::string(kNoteTitle) + "\nPath=" + escape(path.string()) + "\nDeletionDate=" + local_time() + "\n";
    return {};
}

std::error_code choose_in_trash(const Place& place, const std::set<fs::path>& promised, bool simulate,
                                TrashPlace& chosen) {
    FileStatus status;
    if (const std::error_code error = place.look(status))
        return error;
    const TrashFolder home = home_trash();
    if (home.path.empty())
        return std::make_error_code(std::errc::no_such_file_or_directory);
    // It already has a note, which says where it comes from. A second one would only say that it was in the trash.
    if (is_in_trash(place))
        return std::make_error_code(std::errc::operation_not_permitted);
    if (const std::error_code error = simulate ? std::error_code() : create_private_folder(home.path))
        return error;

    struct stat home_status{};
    if (::stat(home.path.c_str(), &home_status) != 0 || home_status.st_dev != status.identity.device) {
        for (const TrashFolder& folder : trash_folders_at(top_of(place.path().parent_path()), ::getuid(), !simulate)) {
            if (!choose_in(folder, place.path(), promised, simulate, chosen))
                return {};
        }
    }
    return choose_in(home, place.path(), promised, simulate, chosen);
}

bool move_to_trash(const std::string& path, std::string* trashed_path) {
    Place from;
    Place to;
    TrashPlace chosen;
    if (Place::open(path, from))
        return false;
    // The note keeps the name for this file: the programs that follow the specification do the same first
    std::error_code error = std::make_error_code(std::errc::file_exists);
    while (error == std::errc::file_exists) {
        error = choose_in_trash(from, {}, false, chosen);
        if (!error)
            error = write_note(trash_note(chosen.file), chosen.note);
    }
    if (error)
        return false;
    if (Place::open(chosen.file, to) || move_without_replacing(from, to)) {
        remove_note(trash_note(chosen.file));
        return false;
    }
    if (trashed_path)
        *trashed_path = chosen.file.string();
    return true;
}

} // namespace platform

#endif // _WIN32
