#include "core/actions/actions.h"

#include "core/actions/work.h"
#include "core/safety/safety.h"
#include "platform/util/paths.h"
#include "platform/util/trash.h"

#include <map>
#include <numeric>

namespace fs = std::filesystem;
using platform::FileIdentity;
using platform::FileKind;
using platform::FileStatus;
using platform::Place;

namespace actions {

std::string_view explain(Reason reason) {
    switch (reason) {
    case Reason::none:
        return "";
    case Reason::simulated:
        return "this was a simulation";
    case Reason::safe_mode:
        return "deleting for good is not allowed unless DISKSENSE_ALLOW_DELETE is 1, yes or true";
    case Reason::missing:
        return "it is no longer there";
    case Reason::changed:
        return "it has changed since it was analysed";
    case Reason::occupied:
        return "there is something else in the place where it goes";
    case Reason::kept_changed:
        return "the copy that stays has changed or is gone";
    case Reason::different:
        return "its content is not the same as that of the copy that stays";
    case Reason::same_file:
        return "it is the same file as the copy that stays, with another name";
    case Reason::other_access:
        return "the copy that stays has another owner or other permissions";
    case Reason::other_disk:
        return "this cannot be done between two disks";
    case Reason::not_a_file:
        return "it is not a normal file";
    case Reason::not_empty:
        return "the folder is not empty";
    case Reason::in_trash:
        return "it is already in the trash";
    case Reason::no_home:
        return "the system does not say where the home folder is";
    case Reason::permanent:
        return "it was deleted for good";
    case Reason::cancelled:
        return "the operation was stopped before";
    }
    return "";
}

namespace {

bool is_exactly(const Place& place, const FileIdentity& identity) {
    FileStatus status;
    return !place.look(status) && status.identity == identity;
}

// Finds the file, and refuses if it is not the one that was analysed
Refusal find(const Target& target, Place& place, FileStatus& status) {
    std::error_code error = Place::open(target.path, place);
    if (!error)
        error = place.look(status);
    if (error == std::errc::no_such_file_or_directory)
        return {Reason::missing, {}};
    if (error)
        return {Reason::none, error};
    return status.identity == target.identity ? Refusal{} : Refusal{Reason::changed, {}};
}

// The same, and begins a step with it
Refusal find(const Item& item, Place& place, FileStatus& status, Step& step) {
    if (const Refusal refusal = find(item.file, place, status))
        return refusal;
    if (item.kept && item.kept->identity.device == status.identity.device &&
        item.kept->identity.file == status.identity.file)
        return {Reason::same_file, {}};
    step.from = place.path();
    step.kind = status.kind;
    step.identity = status.identity;
    step.frees = status.names == 1 || status.kind == FileKind::folder ? status.allocated : 0;
    return {};
}

// The file goes because there is another one with the same content, so that has to be true at this moment
Refusal compare_with_kept(const Item& item, const Step& step) {
    if (!item.kept)
        return {};
    Place file;
    Place kept;
    if (Place::open(item.kept->path, kept) || !is_exactly(kept, item.kept->identity))
        return {Reason::kept_changed, {}};
    bool same = false;
    std::error_code error = Place::open(step.from, file);
    if (!error)
        error = platform::compare(file, kept, same);
    if (error)
        return {Reason::none, error};
    if (!same)
        return {Reason::different, {}};
    // Somebody could have been writing in it at the same time. The other one is looked at again after moving it.
    return is_exactly(kept, item.kept->identity) ? Refusal{} : Refusal{Reason::kept_changed, {}};
}

using Plan = std::function<Refusal(std::size_t file, const std::set<fs::path>& promised, Step& step)>;

Report carry_out(const std::vector<Item>& items, const Options& options, Journal& journal, const Plan& plan) {
    Task task;
    task.files.resize(items.size());
    std::iota(task.files.begin(), task.files.end(), std::size_t{0});
    task.path = [&](std::size_t file) { return items[file].file.path; };
    task.plan = plan;
    task.check = [&](std::size_t file, const Step& step) { return compare_with_kept(items[file], step); };
    Report report = work(task, options, journal);
    finish(journal, report);
    return report;
}

// The attributes that the system reserves for itself say who can use a file too, for example with access lists
std::map<std::string, std::string> attributes_of_the_system(const platform::FileDetails& details) {
    std::map<std::string, std::string> attributes = details.attributes;
    std::erase_if(attributes, [](const auto& each) { return each.first.starts_with("user."); });
    return attributes;
}

} // namespace

Report trash(const std::vector<Item>& items, const Options& options) {
    Journal journal(Operation::trash);
    const Plan plan = [&](std::size_t file, [[maybe_unused]] const std::set<fs::path>& promised, Step& step) {
        Place place;
        FileStatus status;
        if (const Refusal refusal = find(items[file], place, status, step))
            return refusal;
        if (platform::is_in_trash(place))
            return Refusal{Reason::in_trash, {}};
#ifdef _WIN32
        step.way = Way::recycle;
#else
        platform::TrashPlace chosen;
        if (const std::error_code error = platform::choose_in_trash(place, promised, options.simulate, chosen))
            return Refusal{error == std::errc::not_supported ? Reason::no_home : Reason::none, error};
        step.to = chosen.file;
        step.note = platform::trash_note(chosen.file);
        step.note_text = chosen.note;
        step.into_trash = true;
#endif
        return Refusal{};
    };
    return carry_out(items, options, journal, plan);
}

Report quarantine(const std::vector<Item>& items, const fs::path& folder, const Options& options) {
    Journal journal(Operation::quarantine);
    std::error_code error;
    const fs::path base = folder.empty() ? platform::data_folder() / "quarantine" : fs::absolute(folder, error);
    const fs::path own = base / journal.id();
    const Plan plan = [&](std::size_t file, const std::set<fs::path>& promised, Step& step) {
        Place place;
        FileStatus status;
        if (const Refusal refusal = error ? Refusal{Reason::none, error} : find(items[file], place, status, step))
            return refusal;
        step.to = own / place.name();
        while (is_taken(step.to, promised))
            step.to = own / platform::marked_name(place.name(), "." + platform::random_mark().substr(0, 8), 0);
        step.folders = platform::missing_folders(step.to);
        return Refusal{};
    };
    return carry_out(items, options, journal, plan);
}

Report hard_link(const std::vector<Item>& items, const Options& options) {
    Journal journal(Operation::hard_link);
    const Plan plan = [&](std::size_t number, const std::set<fs::path>&, Step& step) {
        const Item& item = items[number];
        if (!item.kept)
            return Refusal{Reason::none, std::make_error_code(std::errc::invalid_argument)};
        Place file;
        Place kept;
        FileStatus status;
        FileStatus kept_status;
        if (const Refusal refusal = find(item, file, status, step))
            return refusal;
        if (find(*item.kept, kept, kept_status))
            return Refusal{Reason::kept_changed, {}};
        if (status.kind != FileKind::file || kept_status.kind != FileKind::file)
            return Refusal{Reason::not_a_file, {}};
        if (status.identity.device != kept_status.identity.device)
            return Refusal{Reason::other_disk, {}};

        platform::FileDetails kept_details;
        std::error_code error = platform::read_details(file, step.details);
        if (!error)
            error = platform::read_details(kept, kept_details);
        if (error)
            return Refusal{Reason::none, error};
        if (status.owner != kept_status.owner || status.group != kept_status.group ||
            status.permissions != kept_status.permissions ||
            attributes_of_the_system(step.details) != attributes_of_the_system(kept_details))
            return Refusal{Reason::other_access, {}};

        step.way = Way::link;
        step.to = kept.path();
        step.kept = kept_status.identity;
        return Refusal{};
    };
    return carry_out(items, options, journal, plan);
}

Report restore(const std::vector<Stored>& items, const Options& options) {
    Journal journal(Operation::restore);
    std::vector<Item> files;
    for (const Stored& stored : items)
        files.push_back({stored.file, {}});
    const Plan plan = [&](std::size_t file, const std::set<fs::path>& promised, Step& step) {
        Place place;
        FileStatus status;
        if (const Refusal refusal = find(files[file], place, status, step))
            return refusal;
        if (platform::is_in_trash(place)) {
            step.note = platform::trash_note(step.from);
            if (platform::read_note(step.note, step.note_text))
                step.note.clear();
        }
        step.comes_back = true;
        return choose_place(items[file].destination, promised, options.another_name, step);
    };
    return carry_out(files, options, journal, plan);
}

Report erase(const std::vector<Item>& items, const Options& options) {
    Journal journal(Operation::erase);
    const Plan plan = [&](std::size_t file, const std::set<fs::path>&, Step& step) {
        if (!safety::deletion_allowed())
            return Refusal{Reason::safe_mode, {}};
        Place place;
        FileStatus status;
        if (const Refusal refusal = find(items[file], place, status, step))
            return refusal;
        if (status.kind == FileKind::other)
            return Refusal{Reason::not_a_file, {}};
        std::error_code error;
        if (status.kind == FileKind::folder && !fs::is_empty(step.from, error))
            return Refusal{error ? Reason::none : Reason::not_empty, error};
        step.way = Way::erase;
        return Refusal{};
    };
    return carry_out(items, options, journal, plan);
}

} // namespace actions
