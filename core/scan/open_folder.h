#ifndef CORE_SCAN_OPEN_FOLDER_H
#define CORE_SCAN_OPEN_FOLDER_H

#include <memory>
#include <string>
#include <system_error>
#include <utility>

#include "core/model/model.h"
#include "libs/utils/file_handle.h"

// A folder while it is read. This is all that the scanner asks the system for, and what is different in Linux and in
// Windows.
class OpenFolder {
public:
    enum class Kind {
        File,
        Folder,
        Other, // A pipe, a device, or a link that is not followed
    };

    explicit OpenFolder(bool followLinks);
    ~OpenFolder();
    OpenFolder(const OpenFolder&) = delete;
    OpenFolder& operator=(const OpenFolder&) = delete;

    // The other functions need this one to go well. If the path is a link, it is always followed when "isRoot".
    std::error_code open(const std::string& path, bool isRoot);

    std::pair<VolumeId, FileId> identity() const;

    // Whether the system makes up what is inside, as in /proc and /sys. Nothing there takes up any space.
    bool isVirtual() const;

    // Goes to the next thing in the folder. Returns false when there are no more or, with an error, when it cannot know
    bool next(std::string& name, std::error_code& error);

    // The next two are about the last thing that next() gave.

    // Fills in what the system knows, which is all but the path and the hashes
    std::error_code describe(Kind& kind, FileEntry& entry) const;
    // Opens a file to read it
    FileHandle openFile(std::error_code& error) const;

private:
    struct System;
    std::unique_ptr<System> m_system;
};

#endif // CORE_SCAN_OPEN_FOLDER_H
