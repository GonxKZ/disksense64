#include "platform/util/files_system.h"

#include <algorithm>
#include <cstring>
#include <random>

namespace fs = std::filesystem;

namespace platform {

std::error_code Place::open(const fs::path& path, Place& place) {
    std::error_code error;
    fs::path clean = fs::absolute(path, error);
    if (error)
        return error;
    // "photos/" is the folder, not a nameless file inside it
    while (!clean.has_filename() && clean.has_relative_path())
        clean = clean.parent_path();
    const fs::path name = clean.filename();
    if (name.empty() || name == "." || name == "..")
        return std::make_error_code(std::errc::invalid_argument);

    Place opened;
    opened.m_name = name;
    opened.m_parent = clean.parent_path();
    error = open_folder(opened.m_parent, opened.m_folder);
    if (!error)
        place = std::move(opened);
    return error;
}

Place Place::sibling(const fs::path& name) const {
    Place other = *this;
    other.m_name = name;
    return other;
}

std::error_code look_at(const fs::path& path, FileStatus& status) {
    Place place;
    const std::error_code error = Place::open(path, place);
    return error ? error : place.look(status);
}

bool is_file(const Place& place, const FileIdentity& file) {
    FileStatus status;
    return !place.look(status) && status.identity.device == file.device && status.identity.file == file.file;
}

bool are_same_file(const Place& one, const Place& other) {
    FileStatus status;
    return !one.look(status) && is_file(other, status.identity);
}

fs::path hidden_name(const std::string& mark) { return ".disksense64-" + mark; }

// The disks that need several steps put a folder on an empty and private one. If that is all that there is in a place,
// takes it away.
static void discard_empty_folder(const Place& place) {
    FileStatus status;
    if (!place.look(status) && status.kind == FileKind::folder && (status.permissions & 0777) == 0700)
        discard(place);
}

std::error_code finish_showing(const Place& hidden, const Place& place) {
    FileStatus status;
    if (hidden.look(status))
        return {};
    if (status.kind == FileKind::folder)
        discard_empty_folder(place);
    return is_file(place, status.identity) ? remove_name(hidden) : std::error_code();
}

std::error_code give_back(const Place& hidden, const Place& place) {
    std::error_code error = show(hidden, place);
    if (error == std::errc::file_exists)
        error = show(hidden, place.sibling(marked_name(place.name(), "." + random_mark().substr(0, 8), 0)));
    return error;
}

std::error_code remove_name_of(const FileIdentity& file, const Place& place, const Place& hidden) {
    const std::error_code not_there = std::make_error_code(std::errc::no_such_file_or_directory);
    if (!is_file(place, file))
        return not_there;
    if (const std::error_code error = hide(place, hidden))
        return error;
    const std::error_code error = is_file(hidden, file) ? remove_name(hidden) : not_there;
    if (!error)
        return error;
    const std::error_code lost = give_back(hidden, place);
    return lost ? lost : error;
}

std::error_code move_without_replacing(const Place& from, const Place& to) {
    return move_without_replacing(from, to, from.sibling(hidden_name(random_mark())));
}

std::error_code finish_move(const Place& from, const Place& to, const Place& hidden) {
    FileStatus status;
    if (are_same_file(hidden, to))
        return remove_name(hidden);
    if (!hidden.look(status))
        return give_back(hidden, from);
    if (from.look(status))
        return {};
    if (status.kind == FileKind::folder)
        discard_empty_folder(to);
    if (!is_file(to, status.identity))
        return {};
    const std::error_code error = remove_name_of(status.identity, from, hidden);
    return error == std::errc::no_such_file_or_directory ? std::error_code() : error;
}

void discard(const Place& place) { [[maybe_unused]] const std::error_code error = remove_name(place); }

Place waiting_room(const Place& aside) { return aside.sibling(fs::path(aside.name()) += ".old"); }

std::error_code exchange(const Place& aside, const Place& file) {
    if (const std::error_code error = exchange_in_one_step(aside, file); error != std::errc::not_supported)
        return error;
    const Place old = waiting_room(aside);
    if (const std::error_code error = hide(file, old))
        return error;
    if (const std::error_code error = show(aside, file)) {
        const std::error_code mending = mend_exchange(aside, file);
        return mending ? mending : error;
    }
    return hide(old, aside);
}

std::error_code mend_exchange(const Place& aside, const Place& file) {
    const Place old = waiting_room(aside);
    FileStatus status;
    // It can have been cut when the old one was already going back
    std::error_code error = finish_showing(old, file);
    if (error || old.look(status) == std::errc::no_such_file_or_directory)
        return error;
    error = finish_showing(aside, file);
    if (error)
        return error;
    // If the new one is still aside, the old one goes back. If it is already in its place, only the last move is left.
    const bool reverting = !aside.look(status);
    return reverting ? show(old, file) : hide(old, aside);
}

std::error_code compare(const Place& one, const Place& other, bool& same) {
    same = false;
    FileStatus status;
    if (const std::error_code error = one.look(status))
        return error;
    if (status.kind == FileKind::link) {
        fs::path target;
        fs::path other_target;
        std::error_code error = read_link(one, target);
        if (!error)
            error = read_link(other, other_target);
        same = !error && target == other_target;
        return error;
    }

    InputFile file;
    InputFile other_file;
    std::error_code error = file.open(one);
    if (!error)
        error = other_file.open(other);
    constexpr std::size_t kBlock = 256 * 1024;
    std::vector<char> blocks(2 * kBlock);
    while (!error) {
        std::size_t size = 0;
        std::size_t other_size = 0;
        error = file.read(blocks.data(), kBlock, size);
        if (!error)
            error = other_file.read(blocks.data() + kBlock, kBlock, other_size);
        if (error || size != other_size || std::memcmp(blocks.data(), blocks.data() + kBlock, size) != 0)
            break;
        if (size < kBlock) {
            same = true;
            break;
        }
    }
    return error;
}

std::vector<fs::path> missing_folders(const fs::path& path) {
    std::vector<fs::path> missing;
    std::error_code error;
    fs::path folder = path.parent_path();
    while (folder.has_relative_path() && !fs::exists(folder, error) && !error) {
        missing.push_back(folder);
        folder = folder.parent_path();
    }
    std::reverse(missing.begin(), missing.end());
    return missing;
}

void remove_empty_folders(const std::vector<fs::path>& folders) {
    for (auto folder = folders.rbegin(); folder != folders.rend(); ++folder) {
        Place place;
        FileStatus status;
        if (!Place::open(*folder, place) && !place.look(status) && status.kind == FileKind::folder)
            discard(place);
    }
}

std::string random_mark() {
    static const char digits[] = "0123456789abcdef";
    std::random_device random;
    std::string mark;
    while (mark.size() < 16)
        mark += digits[random() % 16];
    return mark;
}

// Names are UTF-8 in Linux and UTF-16 in Windows
static bool continues_character(fs::path::value_type unit) {
    return sizeof(unit) == 1 ? (unit & 0xC0) == 0x80 : (unit & 0xFC00) == 0xDC00;
}

fs::path marked_name(const fs::path& name, const std::string& mark, std::size_t reserved) {
    constexpr std::size_t kLongestName = 255;
    constexpr std::size_t kLongestExtension = 20;
    fs::path extension = name.extension();
    if (extension.native().size() > kLongestExtension)
        extension.clear();
    fs::path::string_type stem = name.native().substr(0, name.native().size() - extension.native().size());

    const fs::path end = fs::path(mark) += extension;
    std::size_t room = kLongestName - reserved - end.native().size();
    if (stem.size() > room) {
        while (room > 0 && continues_character(stem[room]))
            --room;
        stem.resize(room);
    }
    return fs::path(stem) += end;
}

} // namespace platform
