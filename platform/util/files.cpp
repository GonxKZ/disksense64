#include "platform/util/files_system.h"

#include <cstring>
#include <random>
#include <vector>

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

std::error_code finish_move(const Place& from, const Place& to) {
    FileStatus here;
    FileStatus there;
    const bool in_both = !from.look(here) && !to.look(there) && here.identity.device == there.identity.device &&
                         here.identity.file == there.identity.file;
    return in_both ? remove_name(from) : std::error_code();
}

// Where the old file waits when an exchange takes more than one step
static Place waiting_room(const Place& aside) { return aside.sibling(fs::path(aside.name()) += ".old"); }

std::error_code exchange(const Place& aside, const Place& file) {
    if (const std::error_code error = exchange_in_one_step(aside, file); error != std::errc::not_supported)
        return error;
    const Place old = waiting_room(aside);
    if (const std::error_code error = move_without_replacing(file, old))
        return error;
    if (const std::error_code error = move_without_replacing(aside, file)) {
        mend_exchange(aside, file);
        return error;
    }
    return move_without_replacing(old, aside);
}

std::error_code mend_exchange(const Place& aside, const Place& file) {
    const Place old = waiting_room(aside);
    FileStatus status;
    // Any of the three moves can be the one that was cut: first and last, here, and the second one below
    std::error_code error = finish_move(old, file);
    if (!error)
        error = finish_move(old, aside);
    if (error || old.look(status) == std::errc::no_such_file_or_directory)
        return error;
    error = finish_move(aside, file);
    if (error)
        return error;
    // If the new one is still aside, the old one goes back. If it is already in its place, only the last move is left.
    const bool reverting = !aside.look(status);
    return move_without_replacing(old, reverting ? file : aside);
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
