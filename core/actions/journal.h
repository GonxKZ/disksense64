#ifndef CORE_ACTIONS_JOURNAL_H
#define CORE_ACTIONS_JOURNAL_H

// The journal: a text file for each operation, in the folder "journal" of the data of the program. Only the person can
// read it, because it has the names of their files. Each line is a word, some values and a mark that says that the
// line is whole:
//
//   journal version=1 operation=trash started=1798612345678901234 ;
//   plan file=0 way=move from=/home/ana/a.txt to=/home/ana/.local/share/Trash/files/a.txt ... ;
//   done file=0 at=/home/ana/.local/share/Trash/files/a.txt ... ;
//   left file=1 from=/home/ana/b.txt ;
//   end ;
//
// What is done to undo it goes at the end, with "undo" in place of "plan", and it finishes with another "end". If the
// last line is not an "end", the program was cut.

#include "core/actions/steps.h"

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace actions {

struct Attempt {
    Step step;
    std::optional<Ending> ending;
    bool settled = false; // the operation reached an "end" after this, so the disk does not have to be looked at
};

struct FileRecord {
    std::filesystem::path path;     // where it was at first
    std::optional<Attempt> action;  // what was done, unless it was left before starting
    std::optional<Attempt> undoing; // the last time that somebody tried to undo it

    FileState state() const;
};

struct OperationRecord {
    std::string id;
    Operation operation = Operation::trash;
    std::chrono::system_clock::time_point started;
    std::map<std::size_t, FileRecord> files; // by their place in the list that was asked for
    bool finished = false;
};

// Writes in the journal of one operation. Nobody else can write in it meanwhile.
class Journal {
public:
    // Takes a new name. The file is created with the first sync().
    explicit Journal(Operation operation);

    // Goes on with one that exists. std::errc::device_or_resource_busy if somebody is working on it.
    static std::error_code open(const std::string& id, Journal& journal, OperationRecord& record);

    const std::string& id() const { return m_id; }
    bool exists() const { return m_exists; }

    // These wait in memory
    void plan(std::size_t file, const Step& step, bool undoing);
    void end(std::size_t file, const Ending& ending);
    void leave(std::size_t file, const std::filesystem::path& path); // without a plan
    void finish();

    // Writes what is waiting, if the file has been created
    std::error_code save();
    // Writes it and waits until the disk has it
    std::error_code sync();

private:
    std::string m_id;
    platform::LockedFile m_file;
    std::string m_waiting;
    bool m_exists = false;
};

// The identifiers of all the operations
std::vector<std::string> journal_ids();
// std::errc::not_supported if a later version of the program has written it, or if it is empty because the program was
// cut when it was going to start
std::error_code read_journal(const std::string& id, OperationRecord& record);
// The last line is an "end". It does not read the rest.
bool is_finished(const std::string& id);
bool is_running(const std::string& id);

} // namespace actions

#endif // CORE_ACTIONS_JOURNAL_H
