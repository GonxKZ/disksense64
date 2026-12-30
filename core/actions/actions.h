#ifndef CORE_ACTIONS_ACTIONS_H
#define CORE_ACTIONS_ACTIONS_H

// The only door through which the two programs change the files of a person. docs/decisiones/0002-una-sola-puerta.md
// says why there is only one, and tests/repo/file_ops checks that nobody opens another.
//
// There are five operations, and all of them guarantee this:
//
// - They only simulate unless they are told otherwise, and then they touch nothing.
// - Without DISKSENSE_ALLOW_DELETE nothing is deleted for good. Only erase() needs it, because the rest can be undone.
// - They act on the file that was analysed. If its disk, its number, its size or its date are other, it is skipped.
//   It is checked before moving it and again when nobody else can reach it by its name; if it was another file, it
//   goes back.
// - They do not follow links: what is moved or deleted is the link.
// - They never replace a file, whoever has put it there.
// - Before touching a file, the journal says in the disk what is going to be done. If it cannot be written, because
//   the disk is full for example, nothing is done.
// - If a file has to go to another disk, it is copied, the copy is compared with it, and only then it is removed.
// - If the program is cut at any point, no file is lost: each one is in its place, where the journal says or, until
//   recover() puts it back, next to its place with a name that starts with ".disksense64-".
// - A file that fails does not stop the rest. There is one result for each, in the same order.
//
// They can be called from several threads at the same time, and with several programs open.

#include "platform/util/files.h"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace actions {

enum class Operation { trash, quarantine, hard_link, restore, erase };

// Why a file has been left as it was
enum class Reason {
    none,
    simulated,    // it would have been done
    safe_mode,    // deleting for good is not allowed
    missing,      // it is no longer there
    changed,      // it is not the one that was analysed, or somebody has written in it since then
    occupied,     // there is something in the place where it goes
    kept_changed, // the copy that stays is gone, or is not the one that was analysed
    different,    // its content is not the same as that of the copy that stays
    same_file,    // both are the same file with two names, so there is nothing to gain
    other_access, // the copy that stays has another owner or other permissions, and with a hard link they would share
                  // them
    other_disk,   // a hard link cannot join two disks, and only files, links and empty folders go from one to another
    not_a_file,   // it is a folder, a pipe or something else that this operation does not admit
    not_empty,    // only empty folders are deleted
    in_trash,     // it is already in the trash
    no_home,      // the system does not say where the home of the person is, so there is no trash nor journal
    permanent,    // what has been deleted for good cannot be undone
    cancelled,    // it was asked to stop before reaching it
};

// The reason as a sentence, in English
std::string_view explain(Reason reason);

enum class Outcome {
    done,
    skipped, // on purpose, and the reason says why
    failed,  // the system did not let it, and the error says why
};

struct Result {
    std::filesystem::path path; // the one that was asked for
    Outcome outcome = Outcome::failed;
    Reason reason = Reason::none;
    std::error_code error;
    std::filesystem::path destination; // where the file is now, if it has moved
    std::uint64_t freed = 0;           // bytes that its disk has got back, or would get back if this is a simulation
    bool copied = false;               // it has gone to another disk, so it has been copied and compared
};

struct Report {
    std::string id;              // the operation in the journal, or empty if there was nothing to write
    std::vector<Result> results; // one for each file, in the same order
    std::error_code error;       // why the operation as a whole could not start or go on, for example the journal
};

// A file, and which one it was when it was analysed: platform::look_at() says it, and so do volumeId, fileId,
// sizeLogical and lastWriteTime of a FileEntry. Of a folder it only says whether something has come in or gone out,
// not what happens further inside.
struct Target {
    std::filesystem::path path;
    platform::FileIdentity identity;
};

struct Item {
    Target file;
    // The copy that stays, when the file goes because it is repeated. Just before acting, both are compared byte by
    // byte; if they are not the same, or the one that stays is gone, the file is left alone.
    std::optional<Target> kept;
};

// Something to put back
struct Stored {
    Target file; // where it is now: in the trash, in a quarantine...
    std::filesystem::path destination;
};

struct Options {
    bool simulate = true;
    // restore() and undo(): if the place is taken, use a free name next to it, such as "notes (2).txt", instead of
    // leaving the file where it is. The destination of the result says which one.
    bool another_name = false;
    // Receives each result as soon as it is known. If it returns false, it is not called again and the rest of the
    // files are left as they are.
    std::function<bool(const Result&)> progress;
};

// Sends files, links and folders to the trash of their disk. If that disk has none and does not admit one, they go to
// the one in the home. The file manager can restore them too.
Report trash(const std::vector<Item>& items, const Options& options = {});

// Moves files, links and folders to a new folder inside `folder`, or inside the data of the program if it is empty.
// Only the person can enter it.
Report quarantine(const std::vector<Item>& items, const std::filesystem::path& folder, const Options& options = {});

// Replaces each file with another name for the copy that stays, so the space of one of them is free. The name does not
// stop existing, except for an instant in the disks that cannot exchange two files in one step, such as NFS. The date
// and the attributes of the file that goes are kept in the journal, and undo() gives them back with a copy of its own.
// Every item needs `kept`, with the same owner and permissions and in the same disk.
Report hard_link(const std::vector<Item>& items, const Options& options = {});

// Puts back what is in the trash or in a quarantine. It creates the folder again if it is gone.
Report restore(const std::vector<Stored>& items, const Options& options = {});

// Deletes files, links and empty folders for good. It cannot be undone, and it only works with the safety mode off.
Report erase(const std::vector<Item>& items, const Options& options = {});

enum class FileState {
    done,
    undone,      // it was done, and then undone
    left,        // it was skipped or it failed: the file is as it was
    interrupted, // the program was cut here, and recover() has not looked at it yet
    unclear,     // somebody has changed one of the two paths half-way. Nothing is lost: look at both
};

struct RecordedFile {
    std::filesystem::path path;        // where it was
    std::filesystem::path destination; // where it went. In a hard link, the copy that stays
    FileState state = FileState::interrupted;
};

struct Record {
    std::string id;
    Operation operation = Operation::trash;
    std::chrono::system_clock::time_point started;
    bool running = false; // another program, or another thread of this one, is still working on it
    std::vector<RecordedFile> files;
};

// What the journal says of all the operations, the last one first. It does not change anything.
std::vector<Record> history();

// Finishes what a program that was cut left half-way: each file ends in its place or where it was going, and the
// journal says which. It leaves alone what is still running. Returns the operations where there was something to do.
// The programs call it when they start.
std::vector<Record> recover();

// Undoes all that is still done in an operation, from the last file to the first, without replacing anything. What
// cannot be undone now is left as it is and can be tried again. The path of each result is where the file was at first.
Report undo(const std::string& id, const Options& options = {});

} // namespace actions

#endif // CORE_ACTIONS_ACTIONS_H
