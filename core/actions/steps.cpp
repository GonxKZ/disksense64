#include "core/actions/steps.h"

#include "platform/util/paths.h"
#include "platform/util/trash.h"

#include <optional>

namespace fs = std::filesystem;
using platform::FileIdentity;
using platform::FileKind;
using platform::FileStatus;
using platform::Place;

namespace actions {

namespace {

Place hidden_next_to(const Place& place, const Step& step) { return place.sibling(platform::hidden_name(step.mark)); }

fs::path hidden_next_to(const fs::path& path, const Step& step) {
    return path.parent_path() / platform::hidden_name(step.mark);
}

Ending left(Refusal why) { return {FileState::left, why, {}, {}}; }

Ending done(const Place& place) {
    FileStatus status;
    // If somebody has already taken it from there, its identity is empty and nothing will be undone by mistake
    [[maybe_unused]] const std::error_code error = place.look(status);
    return {FileState::done, {}, place.path(), status.identity};
}

// The file could not go back to its place
Ending stranded(const Place& place, std::error_code error) {
    return {FileState::unclear, {Reason::none, error}, place.path(), {}};
}

bool is_exactly(const Place& place, const FileIdentity& identity) {
    FileStatus status;
    return !place.look(status) && status.identity == identity;
}

Refusal why_not(const Step& step, const Place& file, std::error_code error) {
    if (error == std::errc::file_exists)
        return {Reason::occupied, {}};
    FileStatus status;
    if (error == std::errc::no_such_file_or_directory) {
        if (file.look(status) == error)
            return {Reason::missing, {}};
        if (!is_exactly(file, step.identity))
            return {Reason::changed, {}};
    }
    return {Reason::none, error};
}

// Takes away what the step has put with a hidden name, which is one more name of another file or a copy. If in the end
// there is another thing in it, or somebody has written in the copy, it stays.
bool discard_ours(const Place& place, const FileIdentity& ours) {
    FileStatus status;
    if (place.look(status) || status.identity.device != ours.device || status.identity.file != ours.file ||
        (status.names == 1 && status.identity != ours))
        return false;
    return !platform::remove_name(place);
}

// Each of these functions assumes that the file was the right one an instant ago, and looks again when nobody else can
// reach it by its name. If something fails, it takes back what it has done, from the last thing to the first.

Ending take(const Step& step, const Place& from, const Place& to) {
    if (const std::error_code error = platform::move_without_replacing(from, to, hidden_next_to(from, step)))
        return left(why_not(step, from, error));
    // Where a person works, somebody can have saved another file with that name as soon as this one came back
    if (step.comes_back || is_exactly(to, step.identity))
        return done(to);
    if (const std::error_code error = platform::move_without_replacing(to, from, hidden_next_to(to, step)))
        return stranded(to, error);
    return left({Reason::changed, {}});
}

Ending take_to_another_disk(const Step& step, const Place& from, const Place& to) {
    const Place copy = hidden_next_to(to, step);
    const Place original = hidden_next_to(from, step);
    std::error_code error = platform::check_can_remove(from);
    if (!error)
        error = platform::copy_to(from, copy);
    if (error == std::errc::directory_not_empty)
        return left({Reason::other_disk, {}});
    if (error == std::errc::not_supported)
        return left({Reason::not_a_file, {}});
    if (error)
        return left(why_not(step, from, error));

    FileStatus copied;
    bool same = step.kind == FileKind::folder; // an empty one has nothing to compare
    if (!same)
        error = platform::compare(from, copy, same);
    if (!error)
        error = copy.look(copied);
    if (!error && same)
        error = platform::hide(from, original);
    if (error || !same) {
        platform::discard(copy);
        return left(error ? why_not(step, from, error) : Refusal{Reason::changed, {}});
    }

    // The original does not go until the other disk has the copy, with its name
    bool placed = false;
    bool changed = !is_exactly(original, step.identity);
    if (!changed) {
        error = platform::show(copy, to);
        placed = !error;
    }
    if (placed)
        error = platform::sync_folder(to);
    if (placed && !error) {
        changed = !is_exactly(original, step.identity); // by a program that had it open
        if (!changed)
            error = platform::remove_name(original);
        if (!changed && !error)
            return done(to);
    }
    const Refusal why = changed                           ? Refusal{Reason::changed, {}}
                        : error == std::errc::file_exists ? Refusal{Reason::occupied, {}}
                                                          : Refusal{Reason::none, error};
    // The copy is hidden again before removing it, unless somebody has already done something with it
    const bool hidden = !placed || (is_exactly(to, copied.identity) && !platform::hide(to, copy));
    if (hidden && !discard_ours(copy, copied.identity) && placed) [[maybe_unused]]
        const std::error_code lost = platform::give_back(copy, to);
    error = platform::show(original, from);
    return error ? stranded(original, error) : left(why);
}

// `file` and `aside`, which is new, were going to exchange their places
Ending not_exchanged(const Step& step, const Place& file, const Place& aside, std::error_code error) {
    const Place old = platform::waiting_room(aside);
    FileStatus status;
    const bool waits = !old.look(status);
    platform::discard(aside);
    return waits ? stranded(old, error) : left(why_not(step, file, error));
}

// Waits until the disk knows that `file` is another one, and removes the one that was there
std::error_code finish_exchange(const Place& file, const Place& old) {
    const std::error_code error = platform::sync_folder(file);
    return error ? error : platform::remove_name(old);
}

// They have done it and something is not right, so what is now in `aside` goes back. `ours` was put in its place.
Ending exchange_back(const Place& file, const Place& aside, const FileIdentity& ours, Refusal why) {
    std::error_code error = platform::exchange(aside, file);
    if (!error) {
        if (discard_ours(aside, ours))
            return left(why);
        // It is from somebody who has just arrived, and who stays with the place
        error = platform::exchange(aside, file);
        return stranded(aside, error ? error : std::make_error_code(std::errc::file_exists));
    }
    const Place old = platform::waiting_room(aside);
    if (!discard_ours(old, ours)) [[maybe_unused]]
        const std::error_code lost = platform::give_back(old, file);
    // Somebody can have taken it away
    error = platform::show(aside, file);
    return error ? stranded(aside, error) : left(why);
}

Ending link(const Step& step, const Place& file, const Place& kept) {
    const Place other = hidden_next_to(file, step);
    if (const std::error_code error = platform::add_name(kept, other)) {
        if (error == std::errc::cross_device_link)
            return left({Reason::other_disk, {}});
        return left(error == std::errc::no_such_file_or_directory ? Refusal{Reason::kept_changed, {}}
                                                                  : Refusal{Reason::none, error});
    }
    if (!is_exactly(other, step.kept)) {
        platform::discard(other);
        return left({Reason::kept_changed, {}});
    }
    if (const std::error_code error = platform::exchange(other, file))
        return not_exchanged(step, file, other, error);
    if (!is_exactly(other, step.identity))
        return exchange_back(file, other, step.kept, {Reason::changed, {}});
    if (!is_exactly(file, step.kept))
        return exchange_back(file, other, step.kept, {Reason::kept_changed, {}});
    const std::error_code error = finish_exchange(file, other);
    return error ? exchange_back(file, other, step.kept, {Reason::none, error}) : done(file);
}

Ending separate(const Step& step, const Place& file) {
    const Place own = hidden_next_to(file, step);
    if (const std::error_code error = platform::copy_to(file, own))
        return left(why_not(step, file, error));
    bool same = false;
    FileStatus copy;
    std::error_code error = platform::write_details(own, step.details);
    if (!error)
        error = platform::compare(file, own, same);
    if (!error)
        error = own.look(copy);
    if (error || !same) {
        platform::discard(own);
        return left(error ? Refusal{Reason::none, error} : Refusal{Reason::changed, {}});
    }
    error = platform::exchange(own, file);
    if (error)
        return not_exchanged(step, file, own, error);
    if (!is_exactly(own, step.identity))
        return exchange_back(file, own, copy.identity, {Reason::changed, {}});
    error = finish_exchange(file, own);
    return error ? exchange_back(file, own, copy.identity, {Reason::none, error}) : done(file);
}

Ending erase(const Step& step, const Place& file) {
    const Place hidden = hidden_next_to(file, step);
    if (const std::error_code error = platform::hide(file, hidden))
        return left(why_not(step, file, error));
    Refusal why{Reason::changed, {}};
    if (is_exactly(hidden, step.identity)) {
        const std::error_code error = platform::remove_name(hidden);
        if (!error)
            return {FileState::done, {}, {}, {}};
        why = error == std::errc::directory_not_empty ? Refusal{Reason::not_empty, {}} : Refusal{Reason::none, error};
    }
    if (const std::error_code error = platform::show(hidden, file))
        return stranded(hidden, error);
    return left(why);
}

#ifdef _WIN32
Ending recycle(const Step& step, const Place& file) {
    fs::path trashed;
    if (const std::error_code error = platform::recycle(file, trashed))
        return left(why_not(step, file, error));
    Place place;
    if (const std::error_code error = Place::open(trashed, place))
        return {FileState::unclear, {Reason::none, error}, trashed, {}};
    if (is_exactly(place, step.identity))
        return done(place);
    if (const std::error_code error = platform::show(place, file))
        return stranded(place, error);
    platform::remove_note(platform::trash_note(trashed));
    return left({Reason::changed, {}});
}
#endif

std::error_code create_folders(const Step& step) {
    std::error_code error;
    for (const fs::path& folder : step.folders) {
        if (step.comes_back)
            fs::create_directory(folder, error);
        else
            error = platform::create_private_folder(folder);
        if (error)
            break;
    }
    return error;
}

Ending act(const Step& step, const Place& from) {
    if (step.way == Way::separate)
        return separate(step, from);
    if (step.way == Way::erase)
        return erase(step, from);
#ifdef _WIN32
    if (step.way == Way::recycle)
        return recycle(step, from);
#endif
    Place to;
    if (const std::error_code error = Place::open(step.to, to))
        return left({Reason::none, error});
    if (step.way == Way::link)
        return link(step, from, to);
    return step.way == Way::copy ? take_to_another_disk(step, from, to) : take(step, from, to);
}

bool is_there(const fs::path& path) {
    FileStatus status;
    return !platform::look_at(path, status);
}

} // namespace

Ending carry_out(const Step& step) {
    Place from;
    FileStatus status;
    std::error_code error = Place::open(step.from, from);
    if (!error)
        error = from.look(status);
    if (error == std::errc::no_such_file_or_directory)
        return left({Reason::missing, {}});
    if (error)
        return left({Reason::none, error});
    if (status.identity != step.identity)
        return left({Reason::changed, {}});

    error = create_folders(step);
    // The note goes first because it keeps the name in the trash
    if (!error && step.into_trash)
        error = platform::write_note(step.note, step.note_text);
    if (error) {
        platform::remove_empty_folders(step.folders);
        return left(error == std::errc::file_exists ? Refusal{Reason::occupied, {}} : Refusal{Reason::none, error});
    }
    const Ending ending = act(step, from);
    const bool note_is_left_over = step.into_trash ? !is_there(step.to) : ending.state == FileState::done;
    if (!step.note.empty() && note_is_left_over)
        platform::remove_note(step.note);
    if (ending.state == FileState::left)
        platform::remove_empty_folders(step.folders);
    return ending;
}

// From here on, what happens after a cut. What nobody recognises is neither moved nor removed.

namespace {

// A place, and what there is in it if there is something
struct Spot {
    explicit Spot(fs::path path)
        : path(std::move(path)) {}

    // It is not an error that there is nothing, not even the folder
    std::error_code look() {
        status.reset();
        FileStatus found;
        std::error_code error = Place::open(path, place);
        has_folder = !error;
        if (!error)
            error = place.look(found);
        if (!error)
            status = found;
        return error == std::errc::no_such_file_or_directory ? std::error_code() : error;
    }

    bool is_version(FileKind kind, const FileIdentity& identity) const {
        return status && same_version(*status, kind, identity);
    }
    // The disks that admit two names for a file keep its number in all the sessions
    bool is_file(const FileIdentity& identity) const { return status && status->identity.file == identity.file; }

    fs::path path;
    Place place;
    bool has_folder = false;
    std::optional<FileStatus> status;
};

Ending still_interrupted(std::error_code error) { return {FileState::interrupted, {Reason::none, error}, {}, {}}; }

Ending unclear(const Spot& where) { return {FileState::unclear, {}, where.status ? where.path : fs::path(), {}}; }

std::error_code look_at_both(Spot& one, Spot& other) {
    const std::error_code error = one.look();
    return error ? error : other.look();
}

// If a file was leaving its hidden name, leaves it with only one
std::error_code finish_showing(Spot& hidden, Spot& place) {
    std::error_code error = look_at_both(hidden, place);
    if (!error && hidden.status && place.status) {
        error = platform::finish_showing(hidden.place, place.place);
        if (!error)
            error = look_at_both(hidden, place);
    }
    return error;
}

// If the file has several names, leaves one
std::error_code finish_move(const Step& step, Spot& from, Spot& to) {
    std::error_code error = look_at_both(from, to);
    if (error || !from.has_folder || !to.has_folder)
        return error;
    // A file that is not the one that had to go was already on its way to where it was
    const bool going_back =
        !step.comes_back && step.kind != FileKind::folder && from.status && !from.is_version(step.kind, step.identity);
    const Place& old_place = going_back ? to.place : from.place;
    const Place& new_place = going_back ? from.place : to.place;
    error = platform::finish_move(old_place, new_place, hidden_next_to(old_place, step));
    if (!error)
        error = platform::finish_move(new_place, old_place, hidden_next_to(new_place, step));
    return error ? error : look_at_both(from, to);
}

Ending recover_move(const Step& step, Spot& from, Spot& to) {
    if (const std::error_code error = finish_move(step, from, to))
        return still_interrupted(error);
    if (from.is_version(step.kind, step.identity))
        return left({});
    // Somebody can have been working with the file since it came back
    if (to.is_version(step.kind, step.identity) || (step.comes_back && !from.status && to.status))
        return done(to.place);
    return from.status && !to.status ? left({}) : unclear(to);
}

Ending recover_copy(const Step& step, Spot& from, Spot& to) {
    Spot copy(hidden_next_to(step.to, step));
    Spot original(hidden_next_to(step.from, step));
    std::error_code error = finish_showing(original, from);
    if (!error)
        error = finish_showing(copy, to);
    if (error)
        return still_interrupted(error);
    if (original.status) {
        // The copy only has its final name once it has been compared
        const bool placed = !copy.status && to.is_version(step.kind, step.identity);
        if (placed && original.is_version(step.kind, step.identity) && !platform::sync_folder(to.place) &&
            !platform::remove_name(original.place))
            return done(to.place);
        // The original is still here, so nobody needs the copy
        if (placed)
            error = platform::hide(to.place, copy.place);
        if (error)
            return still_interrupted(error);
        if (copy.has_folder)
            platform::discard(copy.place);
        if (from.status)
            return unclear(original);
        error = platform::show(original.place, from.place);
        return error ? still_interrupted(error) : left({});
    }
    if (copy.status) {
        if (!from.status)
            return unclear(copy);
        error = platform::remove_name(copy.place);
        return error ? still_interrupted(error) : left({});
    }
    return recover_move(step, from, to);
}

// Looks at both places of an exchange, once it is whole or has not been done
std::error_code finish_exchange(Spot& file, Spot& aside) {
    std::error_code error = look_at_both(file, aside);
    if (!error && file.has_folder)
        error = platform::mend_exchange(aside.place, file.place);
    return error ? error : look_at_both(file, aside);
}

Ending not_finished(const Spot& aside, std::error_code error) {
    if (error != std::errc::file_exists)
        return still_interrupted(error);
    // Somebody has taken the place of the file, which is still waiting. What was going to replace it is not needed.
    platform::discard(aside.place);
    return {FileState::unclear, {Reason::none, error}, platform::waiting_room(aside.place).path(), {}};
}

Ending recover_link(const Step& step, Spot& file) {
    Spot other(hidden_next_to(step.from, step));
    std::error_code error = finish_exchange(file, other);
    if (error)
        return not_finished(other, error);

    if (!other.status) {
        if (file.is_file(step.kept))
            return done(file.place);
        return file.is_file(step.identity) ? left({}) : unclear(file);
    }
    if (other.is_file(step.kept)) {
        // The exchange was not done. This name can go, unless it is the last one of a file that somebody has deleted.
        if (other.status->names < 2 && !file.is_file(step.identity))
            return unclear(other);
        error = platform::remove_name(other.place);
        return error ? still_interrupted(error) : left({});
    }
    // Their content was compared before the exchange. If nobody has written since then, only the last part is missing.
    if (!file.is_file(step.kept) || !file.is_version(FileKind::file, step.kept) ||
        !other.is_version(FileKind::file, step.identity))
        return unclear(other);
    error = platform::sync_folder(file.place);
    if (!error)
        error = platform::remove_name(other.place);
    return error ? still_interrupted(error) : done(file.place);
}

Ending recover_separate(const Step& step, Spot& file) {
    Spot own(hidden_next_to(step.from, step));
    std::error_code error = finish_exchange(file, own);
    if (error)
        return not_finished(own, error);

    platform::FileDetails details;
    const bool separated = file.status && !file.is_file(step.identity) &&
                           file.status->identity.size == step.identity.size &&
                           !platform::read_details(file.place, details) && details.seconds == step.details.seconds;
    if (!own.status) {
        if (separated)
            return done(file.place);
        return file.is_file(step.identity) ? left({}) : unclear(file);
    }
    // Either it was still being copied, or it is what `file` was and there is nothing else to do
    if (!file.is_file(step.identity) && !(separated && own.is_file(step.identity)))
        return unclear(own);
    if (separated)
        error = platform::sync_folder(file.place);
    if (!error)
        error = platform::remove_name(own.place);
    if (error)
        return still_interrupted(error);
    return separated ? done(file.place) : left({});
}

Ending recover_erase(const Step& step, Spot& file) {
    Spot hidden(hidden_next_to(step.from, step));
    if (const std::error_code error = finish_showing(hidden, file))
        return still_interrupted(error);
    if (hidden.status) {
        if (file.status)
            return unclear(hidden);
        const std::error_code error = platform::show(hidden.place, file.place);
        return error ? still_interrupted(error) : left({});
    }
    if (!file.status)
        return {FileState::done, {}, {}, {}};
    return file.is_version(step.kind, step.identity) ? left({}) : unclear(file);
}

Ending recover_recycle(const Step& step, Spot& file) {
    if (const std::error_code error = file.look())
        return still_interrupted(error);
    if (file.is_version(step.kind, step.identity))
        return left({});
    for (const platform::TrashEntry& entry : platform::list_trash()) {
        Spot trashed(platform::path_from_utf8(entry.trashed_path));
        if (platform::path_from_utf8(entry.original_path) == step.from && !trashed.look() &&
            trashed.is_version(step.kind, step.identity))
            return done(trashed.place);
    }
    return file.status ? left({}) : unclear(file);
}

// Leaves a note if there is a file for it, and only then
std::error_code mend_note(const Step& step, const Ending& ending) {
    std::string text;
    const std::error_code error = platform::read_note(step.note, text);
    if (!step.into_trash) {
        if (ending.state == FileState::done && text == step.note_text)
            platform::remove_note(step.note);
        return {};
    }
    const bool is_in = is_there(step.to);
    const bool missing = error == std::errc::no_such_file_or_directory;
    // It can have been cut before it was whole. If it says something else, it is from another file.
    if (missing ? !is_in : (error || !step.note_text.starts_with(text) || (is_in && text == step.note_text)))
        return {};
    platform::remove_note(step.note);
    return is_in ? platform::write_note(step.note, step.note_text) : std::error_code();
}

} // namespace

Ending recover_step(const Step& step) {
    Spot from(step.from);
    Spot to(step.to);
    Ending ending;
    switch (step.way) {
    case Way::move:
        ending = recover_move(step, from, to);
        break;
    case Way::copy:
        ending = recover_copy(step, from, to);
        break;
    case Way::link:
        return recover_link(step, from);
    case Way::separate:
        return recover_separate(step, from);
    case Way::erase:
        return recover_erase(step, from);
    case Way::recycle:
        return recover_recycle(step, from);
    }
    if (step.note.empty() || ending.state == FileState::interrupted)
        return ending;
    const std::error_code error = mend_note(step, ending);
    return error ? still_interrupted(error) : ending;
}

bool same_version(const FileStatus& status, FileKind kind, const FileIdentity& identity) {
    constexpr std::uint64_t kTwoSeconds = 20'000'000;
    const std::uint64_t one = status.identity.modified;
    const std::uint64_t other = identity.modified;
    // Each disk gives folders the size that it wants
    return status.kind == kind && (kind == FileKind::folder || status.identity.size == identity.size) &&
           (one > other ? one - other : other - one) < kTwoSeconds;
}

} // namespace actions
