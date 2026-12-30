#ifndef CORE_ACTIONS_STEPS_H
#define CORE_ACTIONS_STEPS_H

// What is done with one file, whether it is part of an operation or undoes it. The journal keeps each step before it
// starts, with all that it takes to finish it or to take it back if the program is cut in the middle.

#include "core/actions/actions.h"

#include <string>
#include <vector>

namespace actions {

enum class Way {
    move,     // `from` goes to `to`, in the same disk
    copy,     // `from` goes to `to`, in another disk: it is copied, compared and only then removed
    link,     // `from` becomes one more name of `to`, the copy that stays
    separate, // the opposite: `from` becomes a file of its own again
    erase,    // `from` is deleted for good
    recycle,  // `from` goes to the recycle bin of Windows, which chooses its place
};

struct Step {
    Way way = Way::move;
    std::filesystem::path from;
    std::filesystem::path to;

    // Which file is in `from`, and in a link, which one is in `to`. After the program is cut, the disk can have another
    // number, so it does not count then.
    platform::FileKind kind = platform::FileKind::file;
    platform::FileIdentity identity;
    platform::FileIdentity kept;

    // While it is half-way, the file can have for a moment a hidden name next to its own, and this is what it ends in
    std::string mark;

    // The note of the trash. On the way in, it is written before the file goes; on the way out, removed afterwards.
    std::filesystem::path note;
    std::string note_text;
    bool into_trash = false;

    // Whether `to` is a place where a person works. If not, it is in the trash or in a quarantine, and nobody else can
    // enter in the folders that are created for it.
    bool comes_back = false;
    // The folders that `to` needs and do not exist, from the outside in
    std::vector<std::filesystem::path> folders;

    // The date and the attributes that `from` had before being a link, or that it gets back
    platform::FileDetails details;

    // What the disk of `from` gets back when the file goes. The journal does not keep it.
    std::uint64_t frees = 0;
};

// Why something is not done: on purpose, with a reason, or because the system does not let it, with an error
struct Refusal {
    Reason reason = Reason::none;
    std::error_code error;

    explicit operator bool() const { return reason != Reason::none || error; }
};

struct Ending {
    FileState state = FileState::left;
    Refusal why;
    std::filesystem::path place;     // where the file is now
    platform::FileIdentity identity; // and which one it is there
};

// Does it. If it cannot, everything is as it was, except in the only case that ends in `unclear`: something has just
// taken the place where the file had to go back. Then it waits in the one that the ending says.
Ending carry_out(const Step& step);

// Looks at the disk after the program was cut in the middle of a step, and finishes it or takes it back. If the system
// does not let it, the state is still `interrupted` and it can be tried again.
Ending recover_step(const Step& step);

// Whether it is still the file that was in a place, even in another session. The dates of some disks go from two to
// two seconds, and that is the difference that it admits.
bool same_version(const platform::FileStatus& status, platform::FileKind kind, const platform::FileIdentity& identity);

} // namespace actions

#endif // CORE_ACTIONS_STEPS_H
