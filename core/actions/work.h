#ifndef CORE_ACTIONS_WORK_H
#define CORE_ACTIONS_WORK_H

// Takes the files of an operation, or of what undoes it, from the first to the last: the journal says what is going to
// be done with several of them, it is done, and the journal says how each one ended.

#include "core/actions/journal.h"

#include <functional>
#include <set>
#include <vector>

namespace actions {

struct Task {
    std::vector<std::size_t> files; // their numbers in the journal, in the order in which they are done
    bool undoing = false;

    // The one that its result says
    std::function<std::filesystem::path(std::size_t file)> path;
    // Says how to do it, or why not. `promised` has the places that other files are going to take in a moment.
    std::function<Refusal(std::size_t file, const std::set<std::filesystem::path>& promised, Step& step)> plan;
    // The last check before doing it, if there is one
    std::function<Refusal(std::size_t file, const Step& step)> check;
    // Receives how each file ended, if somebody needs it
    std::function<void(std::size_t file, const Ending& ending)> ended;
};

// The journal is left without its "end", which finish() writes
Report work(const Task& task, const Options& options, Journal& journal);
void finish(Journal& journal, Report& report);

bool is_taken(const std::filesystem::path& path, const std::set<std::filesystem::path>& promised);
// Completes a step with the place where a file has to be, if it is free or if another name is admitted
Refusal choose_place(const std::filesystem::path& wanted, const std::set<std::filesystem::path>& promised,
                     bool another_name, Step& step);

} // namespace actions

#endif // CORE_ACTIONS_WORK_H
