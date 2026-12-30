#include "core/actions/work.h"

#include "platform/util/paths.h"
#include "platform/util/trash.h"

#include <algorithm>

namespace fs = std::filesystem;
using platform::FileStatus;
using platform::Place;

namespace actions {

namespace {

// Where a file went, or where it was going when the program was cut
fs::path destination_of(const FileRecord& file) {
    const FileState state = file.state();
    if (!file.action || state == FileState::left)
        return {};
    // It can be waiting next to its place, or next to where it was going back
    const bool going_back = state == FileState::unclear && file.undoing && file.undoing->ending;
    const std::optional<Ending>& ending = going_back ? file.undoing->ending : file.action->ending;
    const bool linked = file.action->step.way == Way::link && state != FileState::unclear;
    return linked || !ending || ending->place.empty() ? file.action->step.to : ending->place;
}

Record describe(const OperationRecord& operation, bool running) {
    Record record{operation.id, operation.operation, operation.started, running, {}};
    for (const auto& [number, file] : operation.files)
        record.files.push_back({file.path, destination_of(file), file.state()});
    return record;
}

// Removes the folders that were created for files that are not there, if nobody else uses them
void remove_unused_folders(const OperationRecord& record) {
    for (const auto& [number, file] : record.files) {
        const FileState state = file.state();
        if (file.undoing && file.undoing->ending && file.undoing->ending->state == FileState::left)
            platform::remove_empty_folders(file.undoing->step.folders);
        if (file.action && (state == FileState::left || state == FileState::undone))
            platform::remove_empty_folders(file.action->step.folders);
    }
}

// Looks at the files of an operation that did not reach its end. Until the system lets it finish with all of them, the
// operation stays open.
std::error_code recover(OperationRecord& record, Journal& journal) {
    std::error_code problem;
    for (auto& [number, file] : record.files) {
        std::optional<Attempt>& attempt = file.undoing ? file.undoing : file.action;
        if (!attempt || attempt->settled)
            continue;
        const Ending ending = recover_step(attempt->step);
        if (ending.state == FileState::interrupted) {
            problem = ending.why.error;
            continue;
        }
        // Whoever wrote how it ended knew more than what can be seen now
        if (attempt->ending && (attempt->ending->state == ending.state || ending.state == FileState::unclear))
            continue;
        journal.end(number, ending);
        attempt->ending = ending;
    }
    if (!problem) {
        remove_unused_folders(record);
        journal.finish();
    }
    const std::error_code error = journal.sync();
    return problem ? problem : error;
}

// What has to be done to undo something that is done
Refusal reverse(const FileRecord& file, const std::set<fs::path>& promised, bool another_name, Step& step) {
    if (!file.action || !file.action->ending)
        return {Reason::none, std::make_error_code(std::errc::invalid_argument)};
    const Step& before = file.action->step;
    const Ending& after = *file.action->ending;
    if (before.way == Way::erase)
        return {Reason::permanent, {}};
    const bool linked = before.way == Way::link;
    Place place;
    FileStatus status;
    std::error_code error = Place::open(linked ? before.from : after.place, place);
    if (!error)
        error = place.look(status);
    if (error == std::errc::no_such_file_or_directory)
        return {Reason::missing, {}};
    if (error)
        return {Reason::none, error};
    if (!same_version(status, before.kind, after.identity))
        return {Reason::changed, {}};
    step.from = place.path();
    step.kind = status.kind;
    step.identity = status.identity;
    step.frees = status.names == 1 ? status.allocated : 0;

    if (linked) {
        step.way = Way::separate;
        step.to = before.to;
        step.details = before.details;
        return {};
    }
    // What was restored from the trash goes back with the same note, which can need another name
    step.into_trash = !before.note.empty() && !before.into_trash;
    step.comes_back = !before.comes_back;
    step.note_text = before.note_text;
    if (before.way == Way::recycle) {
        step.note = platform::trash_note(step.from);
        if (platform::read_note(step.note, step.note_text))
            step.note.clear();
    }
    if (const Refusal refusal = choose_place(before.from, promised, another_name || step.into_trash, step))
        return refusal;
    if (!before.note.empty())
        step.note = step.into_trash ? platform::trash_note(step.to) : before.note;
    return {};
}

} // namespace

std::vector<Record> history() {
    std::vector<Record> records;
    for (const std::string& id : journal_ids()) {
        // Asked before reading, so that what ends meanwhile does not look as if it had been cut
        const bool running = is_running(id);
        OperationRecord record;
        if (!read_journal(id, record))
            records.push_back(describe(record, running && !record.finished));
    }
    std::sort(records.begin(), records.end(), [](const Record& one, const Record& other) {
        return one.started != other.started ? one.started > other.started : one.id > other.id;
    });
    return records;
}

std::vector<Record> recover() {
    std::vector<Record> recovered;
    for (const std::string& id : journal_ids()) {
        Journal journal(Operation::trash);
        OperationRecord record;
        if (is_finished(id) || Journal::open(id, journal, record) || record.finished)
            continue;
        // What cannot be done now is still `interrupted` in the record, and it will be tried again
        [[maybe_unused]] const std::error_code error = recover(record, journal);
        recovered.push_back(describe(record, false));
    }
    return recovered;
}

Report undo(const std::string& id, const Options& options) {
    Report report;
    Journal journal(Operation::trash);
    OperationRecord record;
    report.id = id;
    report.error = Journal::open(id, journal, record);
    if (!report.error && !record.finished && !options.simulate)
        report.error = recover(record, journal);

    Task task;
    task.undoing = true;
    for (auto file = record.files.rbegin(); file != record.files.rend(); ++file) {
        if (file->second.state() == FileState::done)
            task.files.push_back(file->first);
    }
    if (report.error || task.files.empty())
        return report;

    task.path = [&](std::size_t file) { return record.files[file].path; };
    task.plan = [&](std::size_t file, const std::set<fs::path>& promised, Step& step) {
        return reverse(record.files[file], promised, options.another_name, step);
    };
    task.ended = [&](std::size_t file, const Ending& ending) {
        if (ending.state == FileState::done)
            record.files[file].undoing = Attempt{{}, ending, true};
    };
    report = work(task, options, journal);
    if (!options.simulate) {
        remove_unused_folders(record);
        finish(journal, report);
    }
    return report;
}

} // namespace actions
