#ifndef PLATFORM_UTIL_FILES_H
#define PLATFORM_UTIL_FILES_H

// What it takes to change files without losing any, and the C++ library does not have: moving without replacing,
// knowing which file has a name now and waiting until the disk has the data. Only core/actions and the trash use it
// with the files of a person; tests/repo/file_ops checks that nobody else does.
//
// The functions say what went wrong with the codes of the system. Two of them are part of what they promise:
// std::errc::file_exists when the place is taken, and std::errc::cross_device_link when it is in another disk.

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <system_error>

namespace platform {

// Which file it is and how it was. If two looks at a path give the same identity, it is the same file and nobody has
// written in it, unless a program has taken the trouble of hiding it.
struct FileIdentity {
    std::uint64_t device = 0;   // its disk: st_dev, or the serial number of the volume in Windows
    std::uint64_t file = 0;     // its number in the disk: st_ino, or the index of the file in Windows
    std::uint64_t size = 0;     // bytes
    std::uint64_t modified = 0; // 100-nanosecond intervals since 1601, as in core/model/model.h

    bool operator==(const FileIdentity&) const = default;
};

enum class FileKind { file, folder, link, other };

struct FileStatus {
    FileIdentity identity;
    FileKind kind = FileKind::other;
    std::uint64_t names = 1;     // how many names it has. With more than one, taking one away does not free the space
    std::uint64_t allocated = 0; // bytes of the disk that it takes up
    // Who can use it. In Windows they are always 0
    std::uint32_t owner = 0;
    std::uint32_t group = 0;
    std::uint32_t permissions = 0;
};

// What a file has besides its content, its owner and its permissions
struct FileDetails {
    std::int64_t seconds = 0; // when it was modified, since 1970
    std::int32_t nanoseconds = 0;
    std::map<std::string, std::string> attributes; // extended attributes: labels, where it was downloaded from...

    bool operator==(const FileDetails&) const = default;
};

class OpenFolder;

// A name in a folder that stays open. What is done with it happens in that folder, even if somebody moves the folder
// or puts a link in its place meanwhile. If the name is a link, it is the link itself, never what it points to.
class Place {
public:
    // The folder has to exist; the file does not
    static std::error_code open(const std::filesystem::path& path, Place& place);

    // Another name in the same folder
    Place sibling(const std::filesystem::path& name) const;

    // Absolute, with the links on the way already followed
    std::filesystem::path path() const { return m_parent / m_name; }
    const std::filesystem::path& name() const { return m_name; }
    const OpenFolder& folder() const { return *m_folder; }

    std::error_code look(FileStatus& status) const;

private:
    std::filesystem::path m_parent;
    std::filesystem::path m_name;
    std::shared_ptr<const OpenFolder> m_folder;
};

std::error_code look_at(const std::filesystem::path& path, FileStatus& status);

// Gives another place to a file, a link or a folder of the same disk, if that place is free. Some disks need two steps
// for it: first the new name and then taking the old one away. finish_move() takes the second one if the first was
// the last thing that a program did, that is, if both places have the same file.
std::error_code move_without_replacing(const Place& from, const Place& to);
std::error_code finish_move(const Place& from, const Place& to);

// Puts in the place of `file` what is in `aside`, and the other way round. Both are in the same folder. Where the
// disk cannot do it in one step it takes three moves, and mend_exchange() finishes or reverts one that was cut.
std::error_code exchange(const Place& aside, const Place& file);
std::error_code mend_exchange(const Place& aside, const Place& file);

// Gives a file one more name in the same disk (a hard link).
std::error_code add_name(const Place& file, const Place& name);

// Takes a name away. If the file has no other, it is gone for good. A folder has to be empty.
std::error_code remove_name(const Place& place);

// Copies a file, a link or an empty folder with its permissions, its date and its attributes, and waits until the
// disk has it. If something fails it leaves no copy. The owner and the attributes are kept if the system allows it.
std::error_code copy_to(const Place& from, const Place& to);

// Compares two files byte by byte, or where two links point.
std::error_code compare(const Place& one, const Place& other, bool& same);

std::error_code read_details(const Place& file, FileDetails& details);
std::error_code write_details(const Place& file, const FileDetails& details);

// Fails if the person cannot take names away from the folder of this place.
std::error_code check_can_remove(const Place& place);

// Waits until the disk has the names of the folder of this place.
std::error_code sync_folder(const Place& place);

// Creates a folder, and those on the way to it, where only the person can enter. It can exist already.
std::error_code create_private_folder(const std::filesystem::path& path);

// 16 random digits, for names that nobody else uses
std::string random_mark();

// The name with something added before its extension, cut if necessary so that there is room for `reserved` letters
// more: marked_name("photo.jpg", ".2", 0) is "photo.2.jpg".
std::filesystem::path marked_name(const std::filesystem::path& name, const std::string& mark, std::size_t reserved);

// A file to which one process adds text while the others wait or go away. The lock ends with the process, however that
// happens.
class LockedFile {
public:
    LockedFile();
    ~LockedFile();
    LockedFile(LockedFile&&) noexcept;
    LockedFile& operator=(LockedFile&&) noexcept;

    // Only the person can read it. Fails if it exists.
    static std::error_code create(const std::filesystem::path& path, LockedFile& file);
    // std::errc::device_or_resource_busy if another process, or another object of this one, has it
    static std::error_code open(const std::filesystem::path& path, LockedFile& file);
    // Whether somebody has it. Asking does not get in the way of anybody.
    static bool in_use(const std::filesystem::path& path);

    std::error_code append(std::string_view text);
    // Waits until the disk has all that was added
    std::error_code sync();

private:
    struct State;
    std::unique_ptr<State> m_state;
};

} // namespace platform

#endif // PLATFORM_UTIL_FILES_H
