#include "core/actions/work.h"

#include "platform/util/paths.h"

#include <utility>

namespace fs = std::filesystem;
using platform::FileKind;
using platform::FileStatus;
using platform::Place;

namespace actions {

namespace {

// How many files share each wait for the disk. If the program is cut, at most these have to be looked at.
constexpr std::size_t kBatch = 64;

struct Planned {
    std::size_t file = 0;
    Refusal refusal;
    Step step;
};

// Moving is tried first, because only the system knows if two folders are in the same disk. A simulation has to guess.
Refusal simulate(Step& step) {
    Place from;
    if (const std::error_code error = Place::open(step.from, from))
        return {Reason::none, error};
    if (const std::error_code error = platform::check_can_remove(from))
        return {Reason::none, error};
    if (step.way != Way::move)
        return {Reason::simulated, {}};

    Place to;
    fs::path nearest = step.to;
    std::error_code error = Place::open(nearest, to);
    while (error == std::errc::no_such_file_or_directory) {
        nearest = nearest.parent_path();
        error = Place::open(nearest, to);
    }
    FileStatus folder;
    if (!error)
        error = to.sibling(".").look(folder);
    if (error)
        return {Reason::none, error};
    if (folder.identity.device != step.identity.device) {
        step.way = Way::copy;
        if (step.kind == FileKind::folder && !fs::is_empty(step.from, error))
            return {error ? Reason::none : Reason::other_disk, error};
        if (step.kind == FileKind::other)
            return {Reason::not_a_file, {}};
    }
    return {Reason::simulated, {}};
}

class Worker {
public:
    Worker(const Task& task, const Options& options, Journal& journal)
        : m_task(task)
        , m_options(options)
        , m_journal(journal) {}

    Report run() {
        // Without a place for the journal nothing is done
        m_homeless = platform::data_folder().empty();
        if (m_homeless)
            m_report.error = std::make_error_code(std::errc::no_such_file_or_directory);
        auto next = m_task.files.begin();
        while (next != m_task.files.end()) {
            std::vector<Planned> batch;
            m_promised.clear();
            for (; next != m_task.files.end() && batch.size() < kBatch; ++next) {
                Planned planned = plan(*next);
                // The files that go before can bring that folder, so it is planned again after them
                if (!planned.refusal && !planned.step.folders.empty() && !batch.empty())
                    break;
                if (!planned.refusal)
                    m_promised.insert(planned.step.to);
                batch.push_back(std::move(planned));
            }
            announce(batch);
            for (Planned& planned : batch)
                report(planned, act(planned));
            settle();
        }
        m_report.id = m_journal.exists() ? m_journal.id() : "";
        return std::move(m_report);
    }

private:
    Refusal general_refusal() const {
        if (m_cancelled)
            return {Reason::cancelled, {}};
        return {m_homeless ? Reason::no_home : Reason::none, m_report.error};
    }

    Planned plan(std::size_t file) const {
        Planned planned{file, general_refusal(), {}};
        if (!planned.refusal)
            planned.refusal = m_task.plan(file, m_promised, planned.step);
        planned.step.mark = platform::random_mark();
        return planned;
    }

    void announce(const std::vector<Planned>& batch) {
        if (m_options.simulate)
            return;
        bool something = false;
        for (const Planned& planned : batch) {
            if (planned.refusal) {
                if (!m_task.undoing)
                    m_journal.leave(planned.file, m_task.path(planned.file));
                continue;
            }
            m_journal.plan(planned.file, planned.step, m_task.undoing);
            something = true;
        }
        if (something)
            m_report.error = m_journal.sync();
    }

    Ending act(Planned& planned) {
        Refusal refusal = general_refusal();
        if (planned.refusal)
            refusal = planned.refusal;
        if (!refusal && m_task.check)
            refusal = m_task.check(planned.file, planned.step);
        if (!refusal && m_options.simulate)
            refusal = simulate(planned.step);
        if (refusal)
            return {FileState::left, refusal, {}, {}};

        Ending ending = carry_out(planned.step);
        // Somebody can take each name that is chosen, but not so many times
        for (int attempt = 0; attempt < 16 && ending.state == FileState::left && !m_report.error; ++attempt) {
            if (planned.step.way == Way::move && ending.why.error == std::errc::cross_device_link) {
                planned.step.way = Way::copy;
            } else if (ending.why.reason == Reason::occupied) {
                Planned again = plan(planned.file);
                if (again.refusal)
                    break;
                planned.step = std::move(again.step);
                m_promised.insert(planned.step.to);
            } else {
                break;
            }
            m_journal.plan(planned.file, planned.step, m_task.undoing);
            m_report.error = m_journal.sync();
            if (!m_report.error)
                ending = carry_out(planned.step);
        }
        return ending;
    }

    void report(const Planned& planned, const Ending& ending) {
        const Step& step = planned.step;
        const bool done = ending.state == FileState::done;
        const bool simulated = ending.why.reason == Reason::simulated;
        // With a link there is still a file in that place
        const bool stays = step.way == Way::link || step.way == Way::separate;
        Result result;
        result.path = m_task.path(planned.file);
        result.outcome = done ? Outcome::done : ending.why.error ? Outcome::failed : Outcome::skipped;
        result.reason = ending.why.reason;
        result.error = ending.why.error;
        if (!stays)
            result.destination = ending.place;
        if (done || simulated) {
            result.copied = step.way == Way::copy;
            if (step.way == Way::copy || step.way == Way::link || step.way == Way::erase)
                result.freed = step.frees;
        }

        if (!m_options.simulate) {
            if (done)
                m_changed.insert({step.from.parent_path(), stays ? fs::path() : step.to.parent_path()});
            if (!planned.refusal)
                m_journal.end(planned.file, ending);
            if (const std::error_code error = m_journal.save(); error && !m_report.error)
                m_report.error = error;
            if (m_task.ended)
                m_task.ended(planned.file, ending);
        }
        m_cancelled = m_cancelled || (m_options.progress && !m_options.progress(result));
        m_report.results.push_back(std::move(result));
    }

    // Waits until the disk has all the names that have changed
    void settle() {
        for (const fs::path& folder : m_changed) {
            Place place;
            // It can have gone too, if it was one of the files
            if (folder.empty() || Place::open(folder / "any", place))
                continue;
            if (const std::error_code error = platform::sync_folder(place); error && !m_report.error)
                m_report.error = error;
        }
        m_changed.clear();
    }

    const Task& m_task;
    const Options& m_options;
    Journal& m_journal;
    Report m_report;
    std::set<fs::path> m_promised; // where the files of this batch go
    std::set<fs::path> m_changed;  // folders
    bool m_homeless = false;
    bool m_cancelled = false;
};

} // namespace

Report work(const Task& task, const Options& options, Journal& journal) { return Worker(task, options, journal).run(); }

void finish(Journal& journal, Report& report) {
    // Without an "end", the next program that starts looks again at all the files
    if (!journal.exists() || report.error)
        return;
    journal.finish();
    report.error = journal.sync();
}

// If it is not known, it will be when trying to use it
bool is_taken(const fs::path& path, const std::set<fs::path>& promised) {
    FileStatus status;
    return promised.contains(path) || !platform::look_at(path, status);
}

Refusal choose_place(const fs::path& wanted, const std::set<fs::path>& promised, bool another_name, Step& step) {
    std::error_code error;
    step.to = fs::absolute(wanted, error).lexically_normal();
    if (!step.to.has_filename())
        step.to = step.to.parent_path();
    if (error || !step.to.has_filename())
        return {Reason::none, error ? error : std::make_error_code(std::errc::invalid_argument)};
    const fs::path name = step.to.filename();
    for (int number = 2; is_taken(step.to, promised); ++number) {
        if (!another_name)
            return {Reason::occupied, {}};
        step.to.replace_filename(platform::marked_name(name, " (" + std::to_string(number) + ")", 0));
    }
    step.folders = platform::missing_folders(step.to);
    return {};
}

} // namespace actions
